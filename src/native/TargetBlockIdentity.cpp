#include "native/TargetBlockIdentity.h"

#ifdef TACZ_SERVER
#include <Windows.h>
#include <cstring>
#include <fmt/format.h>

#include "ll/api/io/Logger.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/TargetBlock.h"
#include "mod/TaczMod.h"
#include "model/SkinProbeRules.h"
#include "model/TargetBlockRules.h"
#include "native/BulletHole.h"

namespace tacz::native {
namespace {
struct Identity {
    void** table = nullptr;
    model::TargetVftableStatus status = model::TargetVftableStatus::Null;
};

// Inspect the first table slot only: we never call it. No C++ unwinding objects
// in this SEH leaf. The SDK table is module storage, not a world-owned object.
__declspec(noinline) Identity inspect() noexcept {
    Identity result;
    __try {
        result.table = TargetBlock::$vftable();
        if (!result.table) return result;
        MEMORY_BASIC_INFORMATION region{};
        auto address = reinterpret_cast<uintptr_t>(result.table);
        if (!model::addressRangeLooksValid(address, sizeof(void*))
            || !VirtualQuery(result.table, &region, sizeof(region))
            || !model::regionLooksReadable(region.State, region.Protect)) {
            result.status = model::TargetVftableStatus::Unreadable;
            return result;
        }
        auto base = reinterpret_cast<uintptr_t>(region.BaseAddress);
        if (!model::addressRangeLooksValid(base, region.RegionSize)
            || address < base || address + sizeof(void*) > base + region.RegionSize) {
            result.status = model::TargetVftableStatus::Unreadable;
            return result;
        }
        // Volatile forces a real read after VirtualQuery, guarded against a page
        // becoming unreadable in between. A readable non-null table is sufficient.
        auto first = *reinterpret_cast<void* const volatile*>(result.table);
        (void)first;
        result.status = model::TargetVftableStatus::Ready;
        return result;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION
        || GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        result.status = model::TargetVftableStatus::AccessFault;
        return result;
    }
}

Identity const& identity() {
    static Identity const value = [] {
        auto result = inspect();
        auto& logger = TaczMod::getInstance().getSelf().getLogger();
        if (result.status == model::TargetVftableStatus::Ready)
            logger.info("[target-block] source=TargetBlock::$vftable selfcheck=ready table={}", static_cast<void*>(result.table));
        else
            logger.warn("[target-block] source=legacy-name selfcheck={} table={} fallback=minecraft:target (once/process)",
                model::targetVftableStatusName(result.status), static_cast<void*>(result.table));
        return result;
    }();
    return value;
}
} // namespace

void initializeTargetBlockIdentity() { (void)identity(); }

bool serverHoleTarget(Block const& block) {
    auto const& state = identity();
    void** observed = nullptr;
    if (state.status == model::TargetVftableStatus::Ready) {
        // Compare the primary vfptr of the actual BlockType, never Block itself.
        // TargetBlock has the single non-template base BlockType in LL 26.60.7.
        auto const& type = block.getBlockType();
        std::memcpy(&observed, static_cast<void const*>(&type), sizeof(observed));
    }
    auto result = model::targetBlockIdentity(state.status, observed, state.table);
    return result ? *result : holeTargetLegacyName(block);
}

char const* targetBlockIdentitySource() {
    return identity().status == model::TargetVftableStatus::Ready ? "TargetBlock::$vftable" : "legacy-name";
}

std::string targetBlockIdentityDiagnostic() {
    auto const& state = identity();
    return fmt::format("target source={} selfcheck={} table={} fallback={} (per-hit result: /taczhole diag <1..64>)",
        targetBlockIdentitySource(), model::targetVftableStatusName(state.status), static_cast<void*>(state.table),
        state.status != model::TargetVftableStatus::Ready);
}
} // namespace tacz::native
#endif
