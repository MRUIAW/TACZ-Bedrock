#pragma once

#include "model/ParticleTickObserver.h"

class ParticleSystemEngine;
class BaseActorRenderContext;
namespace ParticleSystem { class ParticleEmitterActual; }
namespace tacz::client::particleboundary {
bool enable();
void disable();
void arm(uint64_t window,uint64_t world,int dimension,uint64_t pack) noexcept;
void stop(char const* reason) noexcept;
bool available() noexcept;
class Scope {
    model::particleboundary::Ticket ticket;
    int exceptions=0;
    explicit Scope(model::particleboundary::Ticket value) noexcept;
public:
    Scope(Scope const&)=delete;
    Scope& operator=(Scope const&)=delete;
    ~Scope();
    void complete(bool returned) noexcept;
    static Scope tick(ParticleSystemEngine&,bool paused) noexcept;
    static Scope initializer(ParticleSystem::ParticleEmitterActual&,uint32_t token) noexcept;
    static Scope render(BaseActorRenderContext&) noexcept;
};
}
