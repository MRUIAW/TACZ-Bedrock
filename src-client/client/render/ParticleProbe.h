#pragma once
#include <cstddef>
#include <cstdint>
class LocalPlayer;
class IClientInstance;
class ParticleSystemInterface;
namespace ParticleSystem { class ParticleEmitterActual; }
namespace tacz::client::particleprobe {
void enable();
void disable();
void clear();
void resourceReload(bool inProgress);
void tick(IClientInstance&,LocalPlayer&,ParticleSystemInterface*,uint64_t world,int dimension,uint64_t pack);
// Called only from the existing initializer hook, on its native invocation's
// thread. Read-only scalar observation; no native pointer escapes either call.
uint32_t capture(ParticleSystem::ParticleEmitterActual&) noexcept;
void observed(uint32_t token,ParticleSystem::ParticleEmitterActual&,size_t before) noexcept;
}
