#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "tacz/api/Macro.h"

namespace tacz::api::resource {

// Mirrors com.tacz.guns.api.resource.ResourceManager.
// Allows addon mods to register additional gun pack directories to be scanned
// alongside TaCZ's default gunpacks/ directory on load and /tacz reload.
class ResourceManager {
public:
    struct ExtraEntry {
        std::string           modName;
        std::filesystem::path srcPath;
        std::string           extraDirName;
    };

    // Registers an extra gun pack folder (or parent folder containing gun packs) to load.
    TACZ_API static void registerExportResource(std::string const& modName, std::filesystem::path const& extraFolderPath);

    // Alias matching Java's legacy name.
    TACZ_API static void registerExtraGunPack(std::string const& modName, std::filesystem::path const& extraFolderPath);

    // Returns a snapshot of all registered extra gun pack entries.
    TACZ_NDAPI static std::vector<ExtraEntry> getExtraEntries();

    // Triggers a gun pack reload (including all registered extra entries).
    TACZ_API static void reload();
};

} // namespace tacz::api::resource
