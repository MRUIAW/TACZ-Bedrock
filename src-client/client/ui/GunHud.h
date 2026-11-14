#pragma once
#include "pack/ItemTooltip.h"
#include <string>
class IClientInstance;
namespace tacz::client::hud {
void enable();
void disable();
void releaseWorld(IClientInstance const* client); // only cached owners, no service lookup
void rememberTooltip(std::string text,std::string icon);
void traceTooltipGeneration(std::string const& id,bool shift);
void rememberAttachmentTooltip(pack::AttachmentTooltipVariants variants);
void rememberStaticTooltip(pack::ItemKind kind,std::string const& text);
} // namespace tacz::client::hud
