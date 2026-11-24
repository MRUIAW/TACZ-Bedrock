#pragma once

// Injects loaded gunpack guns, attachments, and ammo into Bedrock's vanilla
// Equipment creative tab via CreativeItemInitializer::initializeFromCraftingItemCatalog.
// Runs on Dedicated BDS and on the client-hosted integrated server.
// Installed in TaczMod::load() because BDS initializes CreativeItemRegistry
// before enableAllMods().
namespace tacz::server::creative {

void load();
void disable();

} // namespace tacz::server::creative
