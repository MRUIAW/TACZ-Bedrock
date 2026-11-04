// Standalone offline probe; compile with production GeoModel/PlayerArms/PackedUV.
#include <fstream>
#include <iostream>
#include "model/PlayerArms.h"
#include "model/PackedUV.h"

int main(int argc, char** argv) {
    using namespace tacz::model;
    if (argc != 2) return 2;
    nlohmann::json output = nlohmann::json::array();
    for (unsigned size : {64u, 128u}) for (auto side : {Arm::Left, Arm::Right})
        for (bool slim : {false, true}) for (bool sleeve : {false, true})
            for (float inset : {0.0f, sleeveUVInsetTexels}) {
                auto vertices = playerArmVertices(side, slim, sleeve, {size,size}, inset);
                nlohmann::json entry{{"size", size}, {"left", side == Arm::Left},
                    {"slim", slim}, {"sleeve", sleeve}, {"inset", inset}};
                entry["vertices"] = nlohmann::json::array();
                for (auto const& v : vertices) entry["vertices"].push_back({
                    {"pos", {v.pos.x, v.pos.y, v.pos.z}}, {"uv", {v.uv.x, v.uv.y}},
                    {"normal", {v.normal.x, v.normal.y, v.normal.z}},
                    {"uv_words", {packUV16(v.uv.x), packUV16(v.uv.y)}}});
                output.push_back(std::move(entry));
            }
    std::ofstream file(argv[1]);
    file << output.dump(2) << '\n';
    if (!file) return 1;
    std::cout << "Exported " << output.size() << " production arm meshes\n";
}
