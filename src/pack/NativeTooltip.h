#pragma once
#include "pack/ItemTooltip.h"
#include <cstdint>
#include <string_view>

namespace tacz::pack {
inline constexpr size_t NativeTooltipByteLimit=64*1024;
inline constexpr unsigned NativeTooltipFrameLimit=8;
enum class TooltipFallback { None, HookUnavailable, LayoutInvalid, OriginException, NotAdopted };
std::string_view tooltipFallbackName(TooltipFallback reason);
bool nativeTooltipKind(ItemKind kind);
bool nativeTooltipStorageValid(size_t content,size_t contentCapacity,size_t formatted,size_t formattedCapacity);
// Ignore format codes and soft-wrap whitespace, but compare the entire visible
// text. A title alone cannot prove that the Shift support list was adopted.
std::string nativeTooltipTextKey(std::string_view text);
bool nativeTooltipLayoutAdopted(std::string_view expected,std::string_view content,
    std::string_view formatted,float width,float height);
struct NativeTooltipState {
    TooltipFallback fallback=TooltipFallback::None;
    unsigned pendingFrames=0;
    bool adopted=false;
    uint64_t lastFrame=~uint64_t(0);
    void reset(bool hookAvailable);
    void fail(TooltipFallback reason);
    void observe(uint64_t frame,bool layoutAdopted,bool textDrawn);
    bool nativeAllowed(bool requested) const { return requested && fallback==TooltipFallback::None; }
};
}
