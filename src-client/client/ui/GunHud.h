#pragma once
#include "pack/ItemTooltip.h"
#include <span>
#include <string>
#include <string_view>
class Font;
class IClientInstance;
class MinecraftUIRenderContext;
class NinePatchLayer;
namespace tacz::client::hud {
void load();
void enable();
void disable();
void onPackReload();
void releaseWorld(IClientInstance const* client); // only cached owners, no service lookup
void rememberTooltip(std::string text,std::string icon);
void traceTooltipGeneration(std::string const& id,bool shift);
void rememberAttachmentTooltip(pack::AttachmentTooltipVariants variants);
void rememberAttachmentTooltip(pack::AttachmentTooltipVariants variants,pack::AttachmentRichTooltip attachment);
void rememberTooltipStyleItem(std::string const& text,pack::ItemKind kind);
enum class TooltipSurface { Inventory, Refit };
bool drawTooltip(MinecraftUIRenderContext& context,Font& bitmapFont,std::span<std::string const> lines,
    float cursorX,float cursorY,float viewportW,float viewportH,float alpha,std::string_view id,bool shift,
    TooltipSurface surface,NinePatchLayer const* layer=nullptr);
bool drawAttachmentTooltip(MinecraftUIRenderContext& context,Font& bitmapFont,pack::AttachmentRichTooltip const& attachment,
    float cursorX,float cursorY,float viewportW,float viewportH,float alpha,std::string_view id,bool shift,
    TooltipSurface surface,NinePatchLayer const* layer=nullptr);
} // namespace tacz::client::hud
