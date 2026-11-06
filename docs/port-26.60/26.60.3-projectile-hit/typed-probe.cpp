#include "mc/world/actor/Actor.h"
#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/entity/components_json_legacy/ProjectileComponent.h"
#include "mc/deps/vanilla_components/ActorTypeComponent.h"
#include <cstddef>
static_assert(entt::type_hash<ProjectileComponent>::value() == 0x94488499);
static_assert(entt::type_hash<ActorTypeComponent>::value() == 0x4f6ba419);
static_assert(sizeof(ProjectileComponent) == 0x300);
static_assert(offsetof(ProjectileComponent,mHitResult) == 0x70);
static_assert(offsetof(HitResult,mPos) == 0x2c);
static_assert(static_cast<int>(ActorType::FireworksRocket) == 0x48);
static_assert(offsetof(Actor,mBuiltInComponents) == 0x240);
extern "C" ProjectileComponent const* probeProjectile(Actor const& actor) {
    return actor.getEntityContext().tryGetComponent<ProjectileComponent>().as_ptr();
}
