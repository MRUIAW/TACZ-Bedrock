#pragma once

#include <Windows.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <type_traits>

#include "model/SkinBindingRules.h"
#include "model/SkinProbeRules.h"

namespace tacz::client::render::skinmemory {

inline std::atomic<uint64_t> queryIntercepts = 0, sehIntercepts = 0;
inline std::atomic<uint64_t> snapshotRejects = 0;
inline thread_local bool measureReads = false;
inline thread_local uint64_t readCalls = 0;
inline thread_local uint64_t queryCalls = 0;
inline thread_local unsigned readDepth = 0;
inline thread_local double readMilliseconds = 0;
struct ReadMeasurement {
    bool active = measureReads;
    bool enabled = false;
    std::chrono::steady_clock::time_point start;
    ReadMeasurement() noexcept {
        if (active) enabled = readDepth++ == 0;
        if (enabled) { start = std::chrono::steady_clock::now(); ++readCalls; }
    }
    ~ReadMeasurement() {
        if (enabled) readMilliseconds += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - start).count();
        if (active) --readDepth;
    }
};

inline bool readable(void const* address, size_t bytes) noexcept {
    ReadMeasurement measurement;
    uintptr_t cursor = reinterpret_cast<uintptr_t>(address);
    if (!model::addressRangeLooksValid(cursor, bytes)) { ++queryIntercepts; return false; }
    auto end = cursor + bytes;
    while (cursor < end) {
        MEMORY_BASIC_INFORMATION region{};
        if (measureReads) ++queryCalls;
        if (!VirtualQuery(reinterpret_cast<void const*>(cursor), &region, sizeof(region))
            || !model::regionLooksReadable(region.State, region.Protect)) { ++queryIntercepts; return false; }
        auto base = reinterpret_cast<uintptr_t>(region.BaseAddress);
        if (!model::addressRangeLooksValid(base, region.RegionSize)
            || base + region.RegionSize <= cursor) { ++queryIntercepts; return false; }
        cursor = (base + region.RegionSize < end) ? base + region.RegionSize : end;
    }
    return true;
}

// Leaf functions contain no C++ objects requiring unwinding. SEH never surrounds
// a render operation or native origin; it only guards this bounded read/copy.
__declspec(noinline) inline bool copyLeaf(void* destination, void const* source, size_t bytes) noexcept {
    if (!readable(source, bytes)) return false;
    __try { if (bytes) std::memcpy(destination, source, bytes); return true; }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION
        || GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        ++sehIntercepts; return false;
    }
}

inline bool copy(void* destination, void const* source, size_t bytes) noexcept {
    ReadMeasurement measurement;
    return copyLeaf(destination, source, bytes);
}

template <class T> bool field(void const* object, size_t offset, T& out) noexcept {
    static_assert(std::is_trivially_copyable_v<T>);
    auto base = reinterpret_cast<uintptr_t>(object);
    return object && model::addressRangeLooksValid(base, offset + sizeof(T))
        && copy(&out, reinterpret_cast<void const*>(base + offset), sizeof(T));
}

struct SharedHeader { uintptr_t object, control; bool operator==(SharedHeader const&) const = default; };
struct ControlHeader { uintptr_t vtable; int32_t strong, weak; };
static_assert(sizeof(SharedHeader) == sizeof(std::shared_ptr<void>));
static_assert(sizeof(ControlHeader) == 16);

inline bool sharedHeader(void const* source, SharedHeader& out) noexcept {
    ReadMeasurement measurement;
    if (!copy(&out, source, sizeof(out))) return false;
    if (!out.object || !out.control) return !out.object && !out.control;
    ControlHeader control{};
    uintptr_t destroy = 0;
    MEMORY_BASIC_INFORMATION code{};
    // MSVC x64 release shared_ptr ABI; validate counts and a mapped executable
    // virtual dispatch target before acquiring ownership. This is a layout probe,
    // not a claim that VirtualQuery proves a C++ object's lifetime.
    bool valid = copy(&control, reinterpret_cast<void const*>(out.control), sizeof(control))
        && model::skinReferenceCountsValid(control.strong, control.weak)
        && copy(&destroy, reinterpret_cast<void const*>(control.vtable), sizeof(destroy));
    if (!valid) return false;
    if (measureReads) ++queryCalls;
    return VirtualQuery(reinterpret_cast<void const*>(destroy), &code, sizeof(code))
        && code.State == MEM_COMMIT && !(code.Protect & (PAGE_GUARD | PAGE_NOACCESS))
        && ((code.Protect & 0xff) == PAGE_EXECUTE || (code.Protect & 0xff) == PAGE_EXECUTE_READ
            || (code.Protect & 0xff) == PAGE_EXECUTE_READWRITE || (code.Protect & 0xff) == PAGE_EXECUTE_WRITECOPY);
}

// Destination must be empty. On a fault do not run a destructor on a partial
// native shared_ptr; at worst an acquired reference is leaked on this fail-close
// path. Caller globally disables binding after this failure.
template <class T> __declspec(noinline) bool retain(std::shared_ptr<T>* destination,
    std::shared_ptr<T> const* source) noexcept {
    __try { *destination = *source; return true; }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION
        || GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        std::memset(destination, 0, sizeof(*destination)); ++sehIntercepts; return false;
    }
}

template <class T> bool retainChecked(std::shared_ptr<T>& destination,
    std::shared_ptr<T> const* source, size_t objectBytes = sizeof(T)) noexcept {
    ReadMeasurement measurement;
    SharedHeader before{}, after{};
    if (!sharedHeader(source, before) || !before.object) return false;
    if (!readable(reinterpret_cast<void const*>(before.object), objectBytes)) return false;
    if (!retain(&destination, source)) return false;
    SharedHeader acquired{};
    std::memcpy(&acquired, &destination, sizeof(acquired));
    if (!copy(&after, source, sizeof(after)) || before != after || before != acquired) {
        // Do not release a control block whose identity changed during acquisition.
        // The bounded failure path sacrifices this reference and disables binding.
        std::memset(&destination, 0, sizeof(destination));
        ++snapshotRejects;
        return false;
    }
    return true;
}

template <class T> __declspec(noinline) bool retainTexture(void* destination, T const* source) noexcept {
    __try { ::new (destination) T(*source); return true; }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION
        || GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        ++sehIntercepts; return false;
    }
}

} // namespace tacz::client::render::skinmemory
