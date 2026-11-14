#include "pack/NativeTooltip.h"

namespace tacz::pack {
std::string_view tooltipFallbackName(TooltipFallback reason) {
    switch (reason) {
    case TooltipFallback::None: return "none";
    case TooltipFallback::HookUnavailable: return "hook-unavailable";
    case TooltipFallback::LayoutInvalid: return "layout-invalid";
    case TooltipFallback::OriginException: return "origin-exception";
    case TooltipFallback::NotAdopted: return "not-adopted";
    }
    return "unknown";
}
bool nativeTooltipKind(ItemKind kind) {
    return kind==ItemKind::Gun || kind==ItemKind::Attachment || kind==ItemKind::Ammo;
}
bool nativeTooltipStorageValid(size_t content,size_t contentCapacity,size_t formatted,size_t formattedCapacity) {
    return content<=contentCapacity && formatted<=formattedCapacity
        && content<=NativeTooltipByteLimit && formatted<=NativeTooltipByteLimit
        && contentCapacity<=NativeTooltipByteLimit*4 && formattedCapacity<=NativeTooltipByteLimit*4;
}
std::string nativeTooltipTextKey(std::string_view text) {
    auto plain=stripFormatting(std::string(text));
    std::string result;
    for (char c:plain) if (c!=' ' && c!='\t' && c!='\r' && c!='\n') result+=c;
    return result;
}
bool nativeTooltipLayoutAdopted(std::string_view expected,std::string_view content,
    std::string_view formatted,float width,float height) {
    if (expected.empty() || expected.size()>NativeTooltipByteLimit || content!=expected
        || formatted.empty() || formatted.size()>NativeTooltipByteLimit
        || !std::isfinite(width) || !std::isfinite(height)
        || width<=0 || height<=0 || width>16384 || height>16384) return false;
    auto key=nativeTooltipTextKey(expected);
    return !key.empty() && key==nativeTooltipTextKey(formatted);
}
void NativeTooltipState::reset(bool hookAvailable) {
    *this={};
    if (!hookAvailable) fail(TooltipFallback::HookUnavailable);
}
void NativeTooltipState::fail(TooltipFallback reason) {
    if (fallback==TooltipFallback::None) fallback=reason;
    adopted=false;
}
void NativeTooltipState::observe(uint64_t frame,bool layoutAdopted,bool textDrawn) {
    if (fallback!=TooltipFallback::None) return;
    adopted=layoutAdopted && textDrawn;
    if (adopted) { pendingFrames=0; lastFrame=frame; return; }
    if (lastFrame==frame) return;
    lastFrame=frame;
    if (++pendingFrames>=NativeTooltipFrameLimit) fail(TooltipFallback::NotAdopted);
}
}
