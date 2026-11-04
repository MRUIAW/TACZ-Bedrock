#pragma once
#include <cstdint>
#include "model/CampfireTrail.h"
class IClientInstance;
class ParticleSystemInterface;
namespace ParticleSystem { class ParticleEmitterActual; }

namespace tacz::client::campfiretrail {
enum class Result { Submitted, Dropped, Native };
model::campfiretrail::Route route(model::ammo::ParticleConfig const& config);
bool dropRemainingIfFull(unsigned remaining);
void rememberNativeAppend(int life);
Result submit(IClientInstance& client,ParticleSystemInterface* system,model::ammo::Candidate const& candidate,int life);
void tick(uint64_t tick);
void clear();
void resourceReload(bool inProgress);
uint32_t capture(ParticleSystem::ParticleEmitterActual& emitter) noexcept;
void observed(uint32_t token,bool appended) noexcept;
} // namespace tacz::client::campfiretrail
