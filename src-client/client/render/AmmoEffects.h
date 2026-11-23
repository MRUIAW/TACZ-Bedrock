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
void driverArrived(uint64_t serial,uint64_t runtime,int64_t unique,int age);
void beforeDrive(uint64_t serial,uint64_t runtime,int64_t unique,Actor*,glm::dvec3 position,glm::dvec3 velocity,int age,bool firstAllowed=true);
void afterDrive(uint64_t serial,uint64_t runtime,int64_t unique,glm::dvec3 previous,glm::dvec3 position,glm::dvec3 velocity,int age);
enum class FirstCancel { Correction, Removed, Expired };
void cancelFirst(uint64_t serial,uint64_t runtime,int64_t unique,FirstCancel);
void draw(LevelRendererPlayer&,BaseActorRenderContext&);
}
