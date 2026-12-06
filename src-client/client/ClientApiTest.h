#pragma once

// /taczapi: client-side tacz::api checks (IClientPlayerGunOperator, ThirdPersonManager, KeepingItemRenderer)
// and the CLIENT event monitor. Off until /tacz debug true.
namespace tacz::client::apitest {

void enable();
void disable();

} // namespace tacz::client::apitest
