#pragma once
#include <optional>
#include <string>
#include <glm/vec2.hpp>
#include "nbt/GunItem.h"
#include "pack/GunPackLoader.h"

class Font;
class ItemStack;
class LocalPlayer;
class MinecraftUIRenderContext;

// The refit screen's gun property diagram panel (Java GunPropertyDiagrams + the S, hide and show buttons of
// GunRefitScreen). The numbers come from model/GunDiagram.h and pack/GunDiagramInputs.h; this file only draws.
namespace tacz::client::refit::diagram {

struct Held {
    nbt::GunItemState const& state;
    pack::GunEntry const& entry;
    ItemStack const& stack;
    LocalPlayer& player;
};

// Refreshes the rows and returns the extra height in lines for both drawing and hit testing.
int prepare(Held const& held, std::string const& locale);

// Draws the panel and its buttons. Returns the tooltip of the S button while the pointer is over it.
std::optional<std::string> draw(MinecraftUIRenderContext& context, Font& font, glm::vec2 size, float rightLimit,
    glm::vec2 pointer, int extraLines, std::string const& locale);

// Handles a click: S switches the fire mode, the hide/show button toggles the panel. Returns true when consumed.
bool click(glm::vec2 size, float rightLimit, float x, float y, int extraLines);

} // namespace tacz::client::refit::diagram
