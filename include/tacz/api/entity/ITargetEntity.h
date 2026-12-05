#pragma once

#include <memory>
#include <string>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"

class Actor;

namespace tacz::api::entity {

// Mirrors com.tacz.guns.api.entity.ITargetEntity.
// Allows mods to handle bullet hits on custom / non-living target entities by actor type ID.
class ITargetEntity {
public:
    virtual ~ITargetEntity() = default;

    // Called on the server thread when a TaCZ bullet hits a matching target entity.
    virtual void onProjectileHit(
        Actor&                  target,
        Actor const*            shooter,
        ResourceLocation const& gunId,
        ResourceLocation const& ammoId,
        float                   damage,
        bool                    headShot
    ) = 0;
};

class TargetEntityRegistry {
public:
    // Registers a handler for entities whose getTypeName() equals actorTypeId (e.g. "mymod:target").
    TACZ_API static void registerHandler(std::string const& actorTypeId, std::shared_ptr<ITargetEntity> handler);

    // Removes a previously registered handler.
    TACZ_API static void unregisterHandler(std::string const& actorTypeId);

    // Looks up the registered handler for actorTypeId, if any.
    TACZ_NDAPI static std::shared_ptr<ITargetEntity> findHandler(std::string const& actorTypeId);
};

} // namespace tacz::api::entity
