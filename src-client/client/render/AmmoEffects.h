#pragma once
#include <cstdint>
#include <glm/glm.hpp>
class Actor;
class BaseActorRenderContext;
class ClientLevel;
class LevelRendererPlayer;
namespace tacz::client::ammo {
void enable();
void disable();
void clear();
void beginTick(ClientLevel&);
void endTick(ClientLevel&);
void beforeDrive(uint64_t serial,Actor*,glm::dvec3 position,glm::dvec3 velocity,int age);
void draw(LevelRendererPlayer&,BaseActorRenderContext&);
}
