#pragma once
#include "pack/ItemTooltip.h"
#include <string>
#include <string_view>
class IClientInstance;
namespace tacz::client::hud {
void load();
void enable();
void disable();
void releaseWorld(IClientInstance const* client); // only cached owners, no service lookup
void rememberTooltip(std::string text,std::string icon);
void traceTooltipGeneration(std::string const& id,bool shift);
void rememberAttachmentTooltip(pack::AttachmentTooltipVariants variants);
void rememberTooltipStyleItem(std::string const& text,pack::ItemKind kind);
void traceRefitTooltipStyle(IClientInstance& client,std::string_view id,bool shift,float cursorX,float cursorY,
    float boxX,float boxY,float boxW,float boxH,float textW,float textH,float wrapHeight,float scale,size_t lines);
} // namespace tacz::client::hud
