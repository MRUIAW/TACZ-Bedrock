#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include "gun/AttachmentRules.h"
#include "gun/SyncedShooterData.h"
#include "gun/UnloadProtocol.h"

// Client -> server refit request and server -> client result for the self-drawn refit screen.
// The server never trusts the client's claim about WHICH attachment type an install touches
// (it reads the real item, like ClientMessageRefitGun); the gun slot and gun id only let the
// server reject a request made against a gun that is no longer the held one.
namespace tacz::gun::refit {

inline constexpr uint32_t Revision = 1;
inline constexpr size_t MaxIdBytes = unload::MaxIdBytes;
inline constexpr size_t MaxRequestBytes = 4 + 1 + 8 + 1 + 2 + MaxIdBytes + 1;
inline constexpr size_t ResultBytes = 4 + 8 + 1 + 1;
inline constexpr int HotbarSlots = 9;
inline constexpr int MaxInventorySlot = 35;
inline constexpr size_t TypeSlots = 6; // SCOPE..EXTENDED_MAG, the first six AttachmentTypes entries

enum class Kind : uint8_t { Install, Unload };
enum class Status : uint8_t { Success, Refused, NoSpace, Stale, Error };

struct Request {
    Kind kind = Kind::Install;
    uint64_t sequence = 0;
    int gunSlot = -1;
    std::string gunId;
    int arg = -1; // Install: inventory slot of the attachment. Unload: index into AttachmentTypes.
    bool operator==(Request const&) const = default;
};
struct Result {
    uint64_t sequence = 0;
    Kind kind = Kind::Install;
    Status status = Status::Error;
    bool operator==(Result const&) const = default;
};

inline std::optional<int> typeIndex(std::string_view type) {
    for (size_t i = 0; i < TypeSlots; ++i) if (type == AttachmentTypes[i].constant) return static_cast<int>(i);
    return std::nullopt;
}
inline std::optional<std::string_view> typeOf(int index) {
    if (index < 0 || static_cast<size_t>(index) >= TypeSlots) return std::nullopt;
    return AttachmentTypes[static_cast<size_t>(index)].constant;
}

inline bool valid(Request const& r) {
    if (!r.sequence || r.gunSlot < 0 || r.gunSlot >= HotbarSlots || !unload::validId(r.gunId)) return false;
    if (r.kind == Kind::Install) return r.arg >= 0 && r.arg <= MaxInventorySlot && r.arg != r.gunSlot;
    return r.kind == Kind::Unload && typeOf(r.arg).has_value();
}
inline bool valid(Result const& r) {
    return r.sequence && r.kind <= Kind::Unload && r.status <= Status::Error;
}

namespace detail {
using sync::detail::put;
struct Reader : sync::detail::Reader {
    bool invalid = false;
    std::string id() {
        auto length = get(2);
        if (truncated || length > MaxIdBytes || length > bytes.size() - offset) { invalid = true; return {}; }
        auto value = std::string(bytes.substr(offset, static_cast<size_t>(length)));
        offset += static_cast<size_t>(length);
        return value;
    }
    bool done() const { return !truncated && !invalid && offset == bytes.size(); }
};
}

inline std::string encode(Request const& r) {
    if (!valid(r)) throw std::invalid_argument("invalid refit request");
    std::string bytes;
    detail::put(bytes, Revision, 4);
    detail::put(bytes, static_cast<uint8_t>(r.kind), 1);
    detail::put(bytes, r.sequence, 8);
    detail::put(bytes, static_cast<uint8_t>(r.gunSlot), 1);
    detail::put(bytes, r.gunId.size(), 2); bytes += r.gunId;
    detail::put(bytes, static_cast<uint8_t>(r.arg), 1);
    return bytes;
}
inline std::string encode(Result const& r) {
    if (!valid(r)) throw std::invalid_argument("invalid refit result");
    std::string bytes;
    detail::put(bytes, Revision, 4);
    detail::put(bytes, r.sequence, 8);
    detail::put(bytes, static_cast<uint8_t>(r.kind), 1);
    detail::put(bytes, static_cast<uint8_t>(r.status), 1);
    return bytes;
}
inline std::optional<Request> decodeRequest(std::string_view bytes) {
    if (bytes.size() > MaxRequestBytes) return {};
    detail::Reader reader{{bytes}};
    if (reader.get(4) != Revision || reader.truncated) return {};
    auto kind = reader.get(1);
    if (kind > static_cast<uint8_t>(Kind::Unload)) return {};
    Request r;
    r.kind = static_cast<Kind>(kind);
    r.sequence = reader.get(8);
    r.gunSlot = static_cast<int>(reader.get(1));
    r.gunId = reader.id();
    r.arg = static_cast<int>(reader.get(1));
    return reader.done() && valid(r) ? std::optional{r} : std::nullopt;
}
inline std::optional<Result> decodeResult(std::string_view bytes) {
    if (bytes.size() != ResultBytes) return {};
    detail::Reader reader{{bytes}};
    if (reader.get(4) != Revision || reader.truncated) return {};
    Result r;
    r.sequence = reader.get(8);
    auto kind = reader.get(1), status = reader.get(1);
    if (kind > static_cast<uint8_t>(Kind::Unload) || status > static_cast<uint8_t>(Status::Error)) return {};
    r.kind = static_cast<Kind>(kind);
    r.status = static_cast<Status>(status);
    return reader.done() && valid(r) ? std::optional{r} : std::nullopt;
}

// Server, one per player: a request is executed at most once and sequences only move forward,
// so a replayed or reordered packet is dropped. reset() on disconnect.
class SequenceGuard {
    uint64_t highest = 0;
public:
    bool accept(uint64_t sequence) {
        if (!sequence || sequence <= highest) return false;
        highest = sequence;
        return true;
    }
    void reset() { highest = 0; }
};

// Client, frame-owned: one request in flight. The result is matched on sequence and kind,
// never applied as a prediction; the screen redraws from the synced inventory afterwards.
class Pending {
    std::optional<Request> request;
public:
    bool busy() const { return request.has_value(); }
    bool expect(Request value) {
        if (request || !valid(value)) return false;
        request = std::move(value);
        return true;
    }
    std::optional<Request> accept(Result const& result) {
        if (!request || !valid(result) || result.sequence != request->sequence || result.kind != request->kind) return std::nullopt;
        auto done = std::move(request);
        request.reset();
        return done;
    }
    void reset() { request.reset(); }
};

} // namespace tacz::gun::refit
