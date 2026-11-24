#pragma once

#include <glm/vec2.hpp>

class BaseActorRenderContext;
class BlockActor;
class BlockSource;
class ItemStackBase;
class MinecraftUIRenderContext;

namespace tacz::client::workbenchrender {

enum class ItemPose {
    FirstPersonRight,
    FirstPersonLeft,
    ThirdPersonRight,
    ThirdPersonLeft,
    Ground,
    Fixed,
};

bool isWorkbenchItem(ItemStackBase const& item);

bool renderWorldBlockActor(BaseActorRenderContext& context, BlockActor& actor, BlockSource& region);

bool renderItem(
    BaseActorRenderContext& context,
    ItemStackBase const&    item,
    ItemPose                pose,
    bool                    useWorldPosLighting = true
);

bool drawGuiIcon(
    MinecraftUIRenderContext& context,
    ItemStackBase const&      item,
    glm::vec2                 pos,
    glm::vec2                 size,
    float                     alpha
);

bool drawGuiQuad(
    BaseActorRenderContext& context,
    ItemStackBase const&    item,
    float                   x,
    float                   y,
    float                   scale,
    float                   alpha,
    float                   light
);

void onPackReload();
void releaseWorld();

} // namespace tacz::client::workbenchrender
