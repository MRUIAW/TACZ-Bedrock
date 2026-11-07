// Offline audit only. Reads exactly one supplied upstream default pack; no Lua execution.
#include "pack/GunPackLoader.h"
#include "pack/GunPackParser.h"
#include "model/GeoModel.h"
#include "model/Animation.h"
#include <fstream>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    namespace fs = std::filesystem;
    using namespace tacz;
    using json = nlohmann::json;
    fs::path root = fs::absolute(argv[1]);
    if (root.filename() != "tacz_default_gun" || !fs::is_regular_file(root / "gunpack.meta.json")) return 2;
    json report = {{"json", json::object()}, {"json_errors", json::object()},
        {"warnings", json::array()}, {"info", json::array()}, {"guns", json::array()},
        {"model_errors", json::object()}, {"animation_errors", json::object()}};
    auto source = pack::openFolderPack(root);
    for (auto const& file : source->list("")) {
        if (!file.ends_with(".json")) continue;
        try {
            auto tree = pack::parseJsonText(*source->read(file));
            report["json"][file] = tree;
            if (file.find("/geo_models/") != std::string::npos) {
                try { (void)model::parseGeoModel(tree); }
                catch (std::exception const& e) { report["model_errors"][file] = e.what(); }
            }
            if (file.ends_with(".animation.json")) {
                try { (void)animation::parseAnimationFile(tree, [&](auto const& s) { report["animation_errors"][file].push_back(s); }); }
                catch (std::exception const& e) { report["animation_errors"][file].push_back(e.what()); }
            }
        } catch (std::exception const& e) { report["json_errors"][file] = e.what(); }
    }
    pack::GunPackRegistry registry;
    std::vector<std::unique_ptr<pack::PackSource>> sources;
    sources.push_back(std::move(source));
    registry.load(std::move(sources),
        [&](auto const& s) { report["info"].push_back(s); },
        [&](auto const& s) { report["warnings"].push_back(s); });
    for (auto const& [id, gun] : registry.guns()) {
        report["guns"].push_back({{"id", id.toString()},
            {"display_loaded", gun.index.display && registry.gunDisplay(*gun.index.display)}});
    }
    report["ammo_loaded"] = registry.ammos().size();
    report["asset_issues"] = json::object();
    for (auto const& [id, issues] : registry.assetIssues()) report["asset_issues"][id.toString()] = issues;
    std::ofstream output(argv[2], std::ios::binary);
    output << report.dump(2) << '\n';
    return output ? 0 : 3;
}
