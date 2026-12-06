#include "tacz/api/resource/ResourceManager.h"

#include <algorithm>
#include <mutex>

#include "mod/TaczMod.h"

namespace tacz::api::resource {
namespace {

std::mutex                              gExtraMutex;
std::vector<ResourceManager::ExtraEntry> gExtraEntries;

} // namespace

void ResourceManager::registerExportResource(
    std::string const&           modName,
    std::filesystem::path const& extraFolderPath
) {
    if (extraFolderPath.empty()) return;
    std::lock_guard lock(gExtraMutex);
    auto const      dup = std::find_if(
        gExtraEntries.begin(),
        gExtraEntries.end(),
        [&](ExtraEntry const& e) { return e.srcPath == extraFolderPath; }
    );
    if (dup != gExtraEntries.end()) return;
    auto namePath = extraFolderPath.lexically_normal();
    if (namePath.has_relative_path() && !namePath.has_filename()) namePath = namePath.parent_path();
    auto const name = namePath.filename().u8string();
    gExtraEntries.push_back(ExtraEntry{
        .modName      = modName,
        .srcPath      = extraFolderPath,
        .extraDirName = std::string(reinterpret_cast<char const*>(name.data()), name.size()),
    });
}

void ResourceManager::registerExtraGunPack(
    std::string const&           modName,
    std::filesystem::path const& extraFolderPath
) {
    registerExportResource(modName, extraFolderPath);
}

std::vector<ResourceManager::ExtraEntry> ResourceManager::getExtraEntries() {
    std::lock_guard lock(gExtraMutex);
    return gExtraEntries;
}

void ResourceManager::reload() { TaczMod::getInstance().reloadGunPacks(); }

} // namespace tacz::api::resource
