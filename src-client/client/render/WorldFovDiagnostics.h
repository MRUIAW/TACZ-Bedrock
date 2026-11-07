#pragma once

#include <cstdint>
#include "client/gameplay/ClientAim.h"

class IClientInstance;
namespace mce { class Camera; }
namespace tacz::client::fovdiag {
void frame();
void result(IClientInstance& client, aim::Snapshot const& state, bool variable, float base, float returned, float frozenBase);
void projection(IClientInstance& client, mce::Camera const& camera, bool firstPerson);
void modelFov(aim::Snapshot const& state, float value);
} // namespace tacz::client::fovdiag
