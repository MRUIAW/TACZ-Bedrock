#pragma once

#include <cstdint>

namespace tacz::api::entity::detail {

// KnockBackModifier storage keyed by actor unique id, so a hit can reset it after the actor is gone.
void resetKnockBackStrength(int64_t uniqueId);

} // namespace tacz::api::entity::detail
