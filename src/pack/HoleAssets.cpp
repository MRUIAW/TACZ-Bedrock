#include "pack/HoleAssets.h"
#include "pack/GunPackParser.h"

namespace tacz::pack {
glm::vec3 holeTracer(GunPackRegistry const& packs,model::hole::Message const& m) {
    auto gunId=ResourceId::parse(m.gun),displayId=ResourceId::parse(m.display);
    GunDisplay const* display=nullptr;
    // Java's default-display sentinel is API semantics, not a pack special case.
    if (displayId && m.display!="tacz:default") display=packs.gunDisplay(*displayId);
    if (!display && gunId) if (auto gun=packs.gun(*gunId);gun && gun->index.display)
        display=packs.gunDisplay(*gun->index.display);
    auto parse=[](nlohmann::json const& j)->std::optional<glm::vec3> {
        auto it=j.find("tracer_color");
        if (it==j.end() || !it->is_string()) return {};
        auto s=it->get<std::string>();
        if (s.find_first_not_of(" \t\r\n")==std::string::npos) return {};
        return model::hole::colour(s);
    };
    if (display) {
        auto ammo=display->raw.find("ammo");
        if (ammo!=display->raw.end() && ammo->is_object()) if (auto c=parse(*ammo)) return *c;
    }
    if (auto id=ResourceId::parse(m.ammo)) if (auto entry=packs.ammo(*id);entry && entry->index.display) {
        if (auto text=packs.readFile(assetPath(*entry->index.display,"display/ammo",".json"),ResourceLookup::Listed))
            if (auto c=parse(parseJsonText(*text))) return *c;
    }
    return glm::vec3(1);
}
}
