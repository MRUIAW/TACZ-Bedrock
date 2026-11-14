// Standalone so allocator replacement cannot affect the main test executable.
// Build with: clang++ -std=c++20 -O2 -Isrc scripts/skin-cache-allocation.cpp -o <exe>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>
#include <cstring>
#include "model/SkinEvaluationCache.h"
#include "model/SkinPixelRules.h"

namespace {
bool measuring = false;
volatile unsigned allocations = 0;
}

void* operator new(std::size_t size) {
    if (measuring) allocations = allocations + 1;
    if (auto* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

int main() {
    using namespace tacz::model;
    measuring = true;
    auto* calibration = ::operator new(32);
    ::operator delete(calibration);
    measuring = false;
    if (allocations != 1) return 1;
    allocations = 0;
    SkinEvaluationKey key{1, 2, 3, 4, 5, 6, 7};
    SkinEvaluationCache cache;
    cache.publish(key, 1000, false);
    unsigned callbacks = 0, formats = 0;
    auto expensive = [&](SkinEvaluationWork) {
        ++callbacks; ++formats;
        auto* temporary = ::operator new(64);
        ::operator delete(temporary);
    };
    measuring = true;
    bool allHits = true;
    for (unsigned frame = 0; frame < 10000; ++frame) {
        allHits &= evaluateSkinWhenNeeded(cache, key, 1000 + frame / 100, expensive)
            == SkinEvaluationWork::CachedFallback;
        if (skinDiagnosticNeedsWork(1, 1, 2, 2)) expensive(SkinEvaluationWork::Refresh);
    }
    measuring = false;
    if (!allHits || allocations || callbacks || formats) return 2;
    std::puts("steady frames=10000 allocations=0 callbacks=0 formats=0");
    measuring = true;
    evaluateSkinWhenNeeded(cache, key, 1500, expensive);
    measuring = false;
    if (allocations != 1 || callbacks != 1 || formats != 1) return 3;
    std::puts("500ms retry allocations=1 callbacks=1 formats=1; allocator calibration passed");
    // Successful owned pixels remain cached beyond the old 500ms TTL. Only
    // scalar dirty checks run; upload decision precedes construction/copy.
    std::vector<uint8_t> pixels(64 * 64 * 4, 127);
    SkinPixelUploadState uploaded;
    SkinPixelUploadKey pixelKey{1, 2, 3, skinPixelHash(pixels), 6, 7, 64, 64, true, false};
    uploaded.publish(pixelKey);
    cache.publish(key, 1000, true, true);
    unsigned copies = 0, uploads = 0, dirtyChecks = 0;
    callbacks = formats = 0; allocations = 0;
    measuring = true;
    for (unsigned frame = 0; frame < 10000; ++frame) {
        evaluateSkinWhenNeeded(cache, key, 1000 + frame, [&](SkinEvaluationWork work) {
            if (work == SkinEvaluationWork::RevalidateNative) { ++dirtyChecks; return; }
            ++callbacks; ++copies;
            std::vector<uint8_t> copy(pixels.size());
            std::memcpy(copy.data(), pixels.data(), pixels.size());
        });
        if (uploaded.needsUpload(pixelKey)) { ++uploads; uploaded.publish(pixelKey); }
        if (skinDiagnosticNeedsWork(1, 1, 2, 2)) ++formats;
    }
    measuring = false;
    if (allocations || copies || uploads || formats || callbacks || dirtyChecks != 10000) return 4;
    std::puts("owned pixels steady frames=10000 allocations=0 copies=0 uploads=0 formats=0 dirtyChecks=10000");
    ++pixelKey.hash;
    if (!uploaded.needsUpload(pixelKey)) return 5;
    uploaded.release(); uploaded.publish(pixelKey);
    uploaded.release();
    if (uploaded.uploads != uploaded.releases) return 6;
    std::puts("owned pixels changed hash reuploads=1 teardown uploads=2 releases=2 live=0");
}
