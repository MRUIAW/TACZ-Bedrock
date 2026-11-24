#pragma once

#include "model/MuzzleFlash.h"

// First-person gun rendering: while the local player holds a gun, the vanilla first-person
// pass is replaced with the gun's TACZ model and texture, read straight from the gun pack.
// Animated CPU-baked meshes; GPU resources belong to a world/pipeline, not the pack cache.
class IClientInstance;
namespace tacz::client::render {

void enable();
void disable();
void onPackReload();
void releaseWorld(IClientInstance const* client); // identity only; never dereferenced
void diagnoseFrame(); // low-rate heartbeat independent of the first-person render hook
// A value copy for later tracer presentation only; no gameplay consumers or native pointers.
// Same world/selection/resources; latest muzzle from this or the previous animation frame.
// Includes legacy view and Java 1.2.0 tracerView (lateral FOV compensation).
std::optional<model::muzzle::Offset> muzzleOffset();

} // namespace tacz::client::render
