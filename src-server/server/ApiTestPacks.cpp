#include "server/ApiTestPacks.h"

#include <algorithm>
#include <exception>
#include <map>
#include <memory>
#include <set>
#include <system_error>

#include <fmt/ranges.h>

#include "mod/TaczMod.h"
#include "server/ApiTest.h"
#include "tacz/api/resource/ResourceManager.h"

namespace tacz::server::apitest {
namespace {

using api::resource::ResourceManager;
using pack::GunPackRegistry;
using pack::ResourceLookup;

std::string pathText(std::filesystem::path const& path) {
    auto const text = path.generic_u8string();
    return {reinterpret_cast<char const*>(text.data()), text.size()};
}

void checkRegistry(
    Report& r,
    std::string_view stage,
    GunPackRegistry const& registry,
    std::vector<std::filesystem::path> const& folders
) {
    std::vector<size_t> packCounts(folders.size());
    std::vector<size_t> gunCounts(folders.size());
    std::vector<size_t> packFolders;
    std::map<std::filesystem::path, size_t> folderIndices;
    for (size_t i = 0; i < folders.size(); ++i) folderIndices.try_emplace(folders[i], i);

    std::vector<std::string> order;
    for (auto const& loaded : registry.packs()) {
        auto it = folderIndices.find(loaded.scanFolder);
        auto index = it == folderIndices.end() ? folders.size() : it->second;
        packFolders.push_back(index);
        if (index < folders.size()) ++packCounts[index];
        order.push_back(fmt::format("{}@{}", loaded.name, index));
    }
    for (auto const& [id, _] : registry.guns()) {
        auto const selected = registry.resolve("data/" + id.ns + "/index/guns/" + id.path + ".json", ResourceLookup::Listed);
        if (selected.empty() || !selected.front().packIndex) continue;
        auto const index = packFolders[*selected.front().packIndex];
        if (index < folders.size()) ++gunCounts[index];
    }

    auto const label = [&](std::string_view name) { return fmt::format("{} {}", stage, name); };
    r.info(fmt::format("{} generation={} total packs={} total guns={}",
        stage, registry.generation(), registry.packs().size(), registry.guns().size()));
    for (size_t i = 0; i < folders.size(); ++i) {
        r.check(label(fmt::format("folder #{}", i)), packCounts[i] > 0 && gunCounts[i] > 0,
            fmt::format("{} packs={} guns={} expected both > 0", pathText(folders[i]), packCounts[i], gunCounts[i]));
    }
    auto const* ak47 = registry.gun({"tacz", "ak47"});
    r.check(label("default pack"), ak47 && ak47->packName == "tacz_default_gun",
        fmt::format("tacz:ak47 source={} expected tacz_default_gun", ak47 ? ak47->packName : "<missing>"));
    auto const knownFolders = std::all_of(packFolders.begin(), packFolders.end(), [&](size_t i) {
        return i < folders.size();
    });
    r.check(label("pack order"), knownFolders && std::is_sorted(packFolders.begin(), packFolders.end()),
        fmt::format("{} expected default #0 then registration order", fmt::join(order, ", ")));

    constexpr auto probe = "assets/apitest_packs/probe/order.txt";
    auto const stack = registry.resolve(probe, ResourceLookup::ListedStack);
    auto const direct = registry.resolve(probe, ResourceLookup::Direct);
    auto const listed = registry.resolve(probe, ResourceLookup::Listed);
    auto const sourceName = [](auto const& result) { return result.empty() ? "<missing>" : result.front().pack; };
    std::set<size_t> probeFolders;
    for (auto const& resource : stack) {
        if (resource.packIndex) probeFolders.insert(packFolders[*resource.packIndex]);
    }
    r.check(label("resource precedence"), probeFolders.size() >= 3 && probeFolders.contains(0)
        && !direct.empty() && !listed.empty()
        && direct.front().packIndex == stack.front().packIndex && listed.front().packIndex == stack.back().packIndex,
        fmt::format("{} folders=[{}] direct={} listed={} expected #0 and >=2 external folders, direct={}, listed={}",
            probe, fmt::join(probeFolders, ", "), sourceName(direct), sourceName(listed), sourceName(stack),
            stack.empty() ? "<missing>" : stack.back().pack));
}

} // namespace

void packChecks(Report& r, Player*) {
    auto& mod = TaczMod::getInstance();
    auto const entries = ResourceManager::getExtraEntries();
    r.check("registered external folders", entries.size() >= 2, fmt::format("actual={} expected >=2", entries.size()));
    std::vector<std::filesystem::path> folders{mod.gunPackDir()};
    for (auto const& entry : entries) {
        r.info(fmt::format("registered #{} {} {}", folders.size(), entry.modName, pathText(entry.srcPath)));
        folders.push_back(entry.srcPath);
    }

    auto const initialRetained = mod.initialGunPacksRetained();
    r.check("generation-zero registry retained", initialRetained,
        fmt::format("actual={} expected=true", initialRetained));

    auto before = mod.gunPacksSnapshot();
    auto const* borrowed = &mod.gunPacks();
    auto const generation = before->generation();
    checkRegistry(r, "before API reload", *before, folders);
    std::weak_ptr<GunPackRegistry const> previous = before;
    before.reset();

    try {
        ResourceManager::reload();
    } catch (std::exception const& e) {
        r.check("ResourceManager::reload", false, e.what());
        return;
    }

    auto const after = mod.gunPacksSnapshot();
    r.check("ResourceManager::reload", after->generation() > generation,
        fmt::format("generation {} -> {} expected increase", generation, after->generation()));
    auto const retained = previous.lock();
    r.check("borrowed registry retained after API reload", retained && retained.get() == borrowed,
        fmt::format("borrowed generation={} retained generation={} expected same registry",
            generation, retained ? std::to_string(retained->generation()) : "<expired>"));
    checkRegistry(r, "after API reload", *after, folders);
}

void registerExtraForTest(Report& r, std::filesystem::path const& path) {
    std::error_code ec;
    if (!std::filesystem::is_directory(path, ec)) {
        r.check("registerExtraGunPack", false, fmt::format("{} expected an existing directory", pathText(path)));
        return;
    }
    ResourceManager::registerExtraGunPack("apitest", path);
    auto const entries = ResourceManager::getExtraEntries();
    auto const it = std::find_if(entries.begin(), entries.end(), [&](auto const& entry) { return entry.srcPath == path; });
    r.check("registerExtraGunPack", it != entries.end(),
        fmt::format("{} total registrations={} expected path present", pathText(path), entries.size()));
}

} // namespace tacz::server::apitest
