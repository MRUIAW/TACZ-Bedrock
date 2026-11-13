#include "client/render/SkinTextureSource.h"

#include <Windows.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <type_traits>
#include <utility>
#include <vector>

#include "client/gameplay/ClientShooter.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/multiplayer/ClientLevel.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/world/actor/player/AnimatedImageData.h"
#include "mc/world/actor/player/PlayerListEntry.h"
#include "mc/world/actor/player/SerializedPersonaPieceHandle.h"
#include "mc/world/actor/player/SerializedSkinImpl.h"
#include "mc/world/level/Level.h"
#include "mod/TaczMod.h"
#include "model/SkinProbeRules.h"

namespace tacz::client::render {
namespace {
using Status = model::SkinProbeStatus;

// No C++ objects or unwinding here. A readable mapping is not an ownership or
// concurrency guarantee; SEH also catches unmapping between VirtualQuery/memcpy.
bool memoryReadable(void const* address, size_t bytes) noexcept {
    auto cursor = reinterpret_cast<uintptr_t>(address);
    if (!model::addressRangeLooksValid(cursor, bytes)) return false;
    auto const end = cursor + bytes;
    while (cursor < end) {
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(reinterpret_cast<void const*>(cursor), &region, sizeof(region))
            || !model::regionLooksReadable(region.State, region.Protect)) return false;
        auto const base = reinterpret_cast<uintptr_t>(region.BaseAddress);
        if (!model::addressRangeLooksValid(base, region.RegionSize)) return false;
        auto const next = base + region.RegionSize;
        if (next <= cursor) return false;
        cursor = next < end ? next : end;
    }
    return true;
}

bool copyReadable(void* destination, void const* source, size_t bytes) noexcept {
    if (!memoryReadable(source, bytes)) return false;
    __try {
        if (bytes) std::memcpy(destination, source, bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// MSVC x64 release STL metadata snapshots: never construct/copy native strings,
// vectors, Blob, SkinImage, Json::Value, or ThreadOwner. Only POD is copied.
struct StringHeader { char storage[16]; uint64_t size, capacity; };
struct VectorHeader { uintptr_t begin, end, capacity; };
struct ImageHeader {
    uint32_t format, width, height, depth;
    uint8_t usage, alpha;
    uint8_t padding[6];
    uintptr_t deleter, data;
    uint64_t bytes;
};
static_assert(sizeof(StringHeader) == sizeof(std::string) && sizeof(StringHeader) == 32);
static_assert(sizeof(VectorHeader) == sizeof(std::vector<AnimatedImageData>) && sizeof(VectorHeader) == 24);
static_assert(sizeof(ImageHeader) == sizeof(SkinImage) && sizeof(ImageHeader) == 48);
static_assert(offsetof(ImageHeader, data) == offsetof(mce::Image, mImageBytes) + sizeof(uintptr_t));
static_assert(sizeof(mce::Blob::pointer_type) == 2 * sizeof(uintptr_t));
static_assert(static_cast<unsigned>(SharedTypes::persona::ArmSizeType::Count) == 2);

// Escape controls/non-ASCII so native content cannot inject additional log lines.
std::string escaped(char const* bytes, size_t count) {
    std::ostringstream text;
    text << '"';
    for (size_t i = 0; i < count; ++i) {
        auto const value = static_cast<unsigned char>(bytes[i]);
        if (value >= 32 && value < 127 && value != '"' && value != '\\') text << bytes[i];
        else text << "\\x" << std::hex << std::setw(2) << std::setfill('0') << unsigned(value);
    }
    text << '"';
    return text.str();
}

struct Probe {
    SerializedSkinImpl const* object;
    std::vector<model::SkinProbeFieldResult> fields;
    std::vector<std::string> lines;

    template <class T> bool read(size_t offset, T& out) const {
        static_assert(std::is_trivially_copyable_v<T>);
        auto const base = reinterpret_cast<uintptr_t>(object);
        if (!object || !model::addressRangeLooksValid(base, offset + sizeof(T))
            || !memoryReadable(object, offset + sizeof(T))) return false;
        return copyReadable(&out, reinterpret_cast<void const*>(base + offset), sizeof(T));
    }

    void result(char const* name, size_t offset, Status status, std::string values) {
        fields.push_back({name, offset, status});
        lines.push_back(std::string("field=") + name + " offset=" + std::to_string(offset)
            + " status=" + std::string(model::skinProbeStatusName(status)) + " " + values);
    }

    void string(char const* name, size_t offset, bool content) {
        StringHeader header{};
        if (!read(offset, header)) return result(name, offset, Status::Unreadable, "header=unreadable");
        auto values = "size=" + std::to_string(header.size) + " capacity=" + std::to_string(header.capacity);
        if (!model::stringLooksValid(header.size, header.capacity))
            return result(name, offset, Status::Invalid, values);
        uintptr_t data = 0;
        bool const sso = header.capacity < 16;
        if (!sso) std::memcpy(&data, header.storage, sizeof(data));
        // Only valid SSO capacities select the local inline snapshot. A heap
        // string may have size < 16 after shrink/clear and still uses its pointer.
        bool const readable = sso || memoryReadable(reinterpret_cast<void const*>(data), header.capacity + 1);
        values += " sso=" + std::to_string(sso) + " dataReadable=" + std::to_string(readable);
        if (!readable) return result(name, offset, Status::Unreadable, values);
        if (content) {
            std::array<char, 2048> bytes{};
            if (sso) std::memcpy(bytes.data(), header.storage, static_cast<size_t>(header.size));
            else if (!copyReadable(bytes.data(), reinterpret_cast<void const*>(data), header.size))
                return result(name, offset, Status::Unreadable, values + " snapshot=unreadable");
            values += " value=" + escaped(bytes.data(), header.size);
        }
        result(name, offset, Status::Ok, values);
    }

    void image(char const* name, size_t offset, bool details) {
        ImageHeader header{};
        if (!read(offset, header)) return result(name, offset, Status::Unreadable, "header=unreadable");
        auto values = "width=" + std::to_string(header.width) + " height=" + std::to_string(header.height)
            + " bytes=" + std::to_string(header.bytes);
        if (details) values += " format=" + std::to_string(header.format) + " depth=" + std::to_string(header.depth)
            + " usage=" + std::to_string(header.usage) + " alphaUsage=" + std::to_string(header.alpha)
            + " colorspace=not-a-separate-SDK-member";
        if (!model::imageLooksValid(header.width, header.height, header.bytes)
            || !model::imageScalarsLookValid(header.format, header.depth, header.usage, header.alpha))
            return result(name, offset, Status::Invalid, values + " dataReadable=not-checked");
        bool const readable = memoryReadable(reinterpret_cast<void const*>(header.data), header.bytes);
        values += " dataReadable=" + std::to_string(readable);
        // Deliberately no pixel read, including no optional 16-byte sample.
        result(name, offset, readable ? Status::Ok : Status::Unreadable, values + " pixelRead=0");
    }

    void vector(char const* name, size_t offset, size_t stride) {
        VectorHeader header{};
        if (!read(offset, header)) return result(name, offset, Status::Unreadable, "header=unreadable");
        auto values = "begin=" + std::to_string(header.begin) + " end=" + std::to_string(header.end)
            + " capacityEnd=" + std::to_string(header.capacity);
        if (!model::vectorRangeLooksValid(header.begin, header.end, header.capacity, stride))
            return result(name, offset, Status::Invalid, values + " count=invalid");
        values += " count=" + std::to_string((header.end - header.begin) / stride);
        bool const readable = memoryReadable(reinterpret_cast<void const*>(header.begin), header.capacity - header.begin);
        result(name, offset, readable ? Status::Ok : Status::Unreadable,
            values + " dataReadable=" + std::to_string(readable) + " elementRead=0");
    }

    void scalar(char const* name, size_t offset, bool arm) {
        uint8_t raw = 0;
        if (!read(offset, raw)) return result(name, offset, Status::Unreadable, "raw=unreadable");
        bool const valid = arm ? model::armSizeLooksValid(raw) : model::boolLooksValid(raw);
        result(name, offset, valid ? Status::Ok : Status::Invalid, "raw=" + std::to_string(raw));
    }

    void json(size_t offset) {
        uint8_t type = 0;
        // Only the public type_ byte is inspected. No internal pointer traversal.
        if (!object || !memoryReadable(object, offset + sizeof(Json::Value))
            || !read(offset + offsetof(Json::Value, type_), type))
            return result("mGeometryData", offset, Status::Unreadable, "type=unreadable empty=skipped-MCAPI");
        bool const valid = model::jsonTypeLooksValid(type);
        result("mGeometryData", offset, valid ? Status::Ok : Status::Invalid,
            "type=" + std::to_string(type) + " isNull=" + (valid ? (type == 0 ? "1" : "0") : "unknown")
                + " empty=skipped-MCAPI internalRead=0");
    }

    void run() {
        string("mFullId", offsetof(SerializedSkinImpl, mFullId), true);
        string("mId", offsetof(SerializedSkinImpl, mId), true);
        string("mDefaultGeometryName", offsetof(SerializedSkinImpl, mDefaultGeometryName), true);
        string("mResourcePatch", offsetof(SerializedSkinImpl, mResourcePatch), false);
        image("mSkinImage", offsetof(SerializedSkinImpl, mSkinImage), true);
        image("mCapeImage", offsetof(SerializedSkinImpl, mCapeImage), false);
        vector("mSkinAnimatedImages", offsetof(SerializedSkinImpl, mSkinAnimatedImages), sizeof(AnimatedImageData));
        json(offsetof(SerializedSkinImpl, mGeometryData));
        scalar("mArmSizeType", offsetof(SerializedSkinImpl, mArmSizeType), true);
        scalar("mIsPersona", offsetof(SerializedSkinImpl, mIsPersona), false);
        vector("mPersonaPieces", offsetof(SerializedSkinImpl, mPersonaPieces), sizeof(SerializedPersonaPieceHandle));
        string("mAnimationData", offsetof(SerializedSkinImpl, mAnimationData), false);
    }
};
} // namespace

bool probeSkinObject() {
    auto const world = shooter::worldToken();
    if (!world) return false;
    auto client = ll::service::getClientInstance();
    if (!client || !shooter::ownsClient(&*client)) return false;
    auto* level = client->getLevel();
    auto* player = client->getLocalPlayer();
    if (!level || !player) return false;
    auto const* ref = player->mSkin.get();
    // Retain each shared_ptr before touching mObject; never copy ThreadOwner.
    using Owner = std::remove_cvref_t<decltype(ref->mSkinImpl)>;
    Owner first = ref ? ref->mSkinImpl : Owner{};
    auto const& list = std::as_const(*level).getPlayerList();
    auto const entry = list.find(player->getUuid());
    bool const found = entry != list.end();
    Owner second = found ? entry->second.mSkin->mSkinImpl : Owner{};
    bool const sameObject = first && second && first.get() == second.get();
    bool const sameControlBlock = first && second && !first.owner_before(second) && !second.owner_before(first);
    Probe path1{first ? &first.get()->mObject : nullptr, {}, {}};
    Probe path2{second ? &second.get()->mObject : nullptr, {}, {}};
    if (shooter::worldToken() != world) return false;
    path1.run();
    path2.run();
    if (shooter::worldToken() != world) return false;
    auto& logger = TaczMod::getInstance().getSelf().getLogger();
    logger.info("[skin-probe] world={} path1Present={} path2Found={} path2Present={} sameObject={} sameControlBlock={} threadFieldsRead=0 pixelRead=0 jsonContentRead=0",
        world, bool(first), found, bool(second), sameObject, sameControlBlock);
    for (auto const& line : path1.lines) logger.info("[skin-probe] path=1 {}", line);
    logger.info("[skin-probe] path=1 {}", model::skinProbeSummary(path1.fields));
    for (auto const& line : path2.lines) logger.info("[skin-probe] path=2 {}", line);
    logger.info("[skin-probe] path=2 {}", model::skinProbeSummary(path2.fields));
    return true;
}
} // namespace tacz::client::render
