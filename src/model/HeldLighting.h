#pragma once

namespace tacz::model {
// Delegate sampling/normalization/light-volume handling to the same actor setup
// used by native held items. Do not cache it with immutable gun/arm geometry:
// local light can change without a pose or skin change, and effects overwrite it.
template <typename Manager,typename Screen,typename Context,typename Player>
void setupHeldLighting(Manager& manager,Screen& screen,Context& context,Player& player) {
    manager.setupShaderParameters(screen,context,player,context.mFrameAlpha);
}
} // namespace tacz::model
