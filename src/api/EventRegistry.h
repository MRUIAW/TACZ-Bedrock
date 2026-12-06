#pragma once

namespace tacz::api::event {

// LeviLamina only accepts listeners for (and only delivers) events whose id has an emitter
// registered with EventBus::setEventEmitter. Registers every public TaCZ event under this mod.
// Idempotent; call from TaczMod::load (before dependants add listeners) and enable.
// Returns how many of them the bus knows afterwards.
int registerEventIds();

} // namespace tacz::api::event
