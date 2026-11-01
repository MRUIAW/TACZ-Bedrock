#include <ostream>
#include <doctest/doctest.h>
#include "model/MuzzleMaterialDiagnostics.h"

using namespace tacz::model::muzzle;

TEST_CASE("Muzzle debug layer parser accepts only the documented values") {
    CHECK(parseDiagnosticLayer("both")==DiagnosticLayer::Both);
    CHECK(parseDiagnosticLayer("background")==DiagnosticLayer::Background);
    CHECK(parseDiagnosticLayer("energy")==DiagnosticLayer::Energy);
    for (auto value:{"","Both","BACKGROUND","glow","all","none","energy "," background"})
        CHECK_FALSE(parseDiagnosticLayer(value));
    for (auto layer:{DiagnosticLayer::Both,DiagnosticLayer::Background,DiagnosticLayer::Energy})
        CHECK(parseDiagnosticLayer(diagnosticLayerName(layer))==layer);
}

TEST_CASE("Muzzle debug layer defaults to both and only gates the selected draw") {
    LayerDiagnostic diagnostic;
    CHECK(diagnostic.layer==DiagnosticLayer::Both);
    CHECK(diagnostic.draws(false));
    CHECK(diagnostic.draws(true));
    for (auto value:{"background","energy","both"}) {
        auto parsed=parseDiagnosticLayer(value);
        REQUIRE(parsed);
        diagnostic.layer=*parsed;
        CHECK(diagnostic.draws(false)==(value!=std::string_view("energy")));
        CHECK(diagnostic.draws(true)==(value!=std::string_view("background")));
    }
}

TEST_CASE("Muzzle debug layer resets on world exit even without render resources") {
    LayerDiagnostic diagnostic;
    CHECK_FALSE(diagnostic.reset());
    for (auto layer:{DiagnosticLayer::Background,DiagnosticLayer::Energy}) {
        diagnostic.layer=layer;
        CHECK(diagnostic.reset());
        CHECK(diagnostic.layer==DiagnosticLayer::Both);
        CHECK(diagnostic.draws(false));
        CHECK(diagnostic.draws(true));
        CHECK_FALSE(diagnostic.reset());
    }
}

TEST_CASE("Muzzle RTX experiment parses exact options and resets to blend") {
    CHECK(parseRtxMaterial("blend")==RtxMaterial::Blend);
    CHECK(parseRtxMaterial("cutout")==RtxMaterial::Cutout);
    CHECK(parseRtxMaterial("entity")==RtxMaterial::Entity);
    for (auto value:{"","Blend","CUTOUT","both","opaque","blend "," entity"})
        CHECK_FALSE(parseRtxMaterial(value));
    RtxMaterialSelection selection;
    CHECK(selection.material==RtxMaterial::Blend);
    CHECK_FALSE(selection.reset());
    for (auto material:{RtxMaterial::Blend,RtxMaterial::Cutout,RtxMaterial::Entity}) {
        CHECK(parseRtxMaterial(rtxMaterialName(material))==material);
        selection.material=material;
        CHECK(selection.reset()==(material!=RtxMaterial::Blend));
        CHECK(selection.material==RtxMaterial::Blend);
        CHECK_FALSE(selection.reset());
    }
}

TEST_CASE("Muzzle RTX material options never alter normal or deferred entity constants") {
    for (int lighting:{-1,0,2}) for (auto material:{RtxMaterial::Blend,RtxMaterial::Cutout,RtxMaterial::Entity}) {
        auto choice=selectMaterial(lighting,material);
        CHECK(choice.blockIndex==-1);
        CHECK_FALSE(choice.cutoutTexture());
        CHECK(choice.uv(false)==std::array<float,4>{0,0,1,1});
        CHECK(choice.uv(true)==std::array<float,4>{1,1,1,1});
    }
}

TEST_CASE("Muzzle RTX block options use gun materials textures and constants with independent layer isolation") {
    for (auto material:{RtxMaterial::Blend,RtxMaterial::Cutout,RtxMaterial::Entity}) {
        auto choice=selectMaterial(1,material);
        CHECK(choice.blockIndex==(material==RtxMaterial::Blend ? 7 : material==RtxMaterial::Cutout ? 6 : -1));
        CHECK(choice.cutoutTexture()==(material==RtxMaterial::Cutout));
        CHECK(choice.uv(false)==std::array<float,4>{0,0,1,1});
        CHECK(choice.uv(true)==(material==RtxMaterial::Entity ? std::array<float,4>{1,1,1,1} : std::array<float,4>{0,0,1,1}));
        for (auto layer:{DiagnosticLayer::Both,DiagnosticLayer::Background,DiagnosticLayer::Energy}) {
            LayerDiagnostic diagnostic{layer};
            CHECK(diagnostic.draws(false)==(layer!=DiagnosticLayer::Energy));
            CHECK(diagnostic.draws(true)==(layer!=DiagnosticLayer::Background));
        }
    }
}

TEST_CASE("Muzzle RTX evidence is bounded per world option and actually drawn layer") {
    RtxMaterialDiagnostic diagnostic;
    CHECK_FALSE(diagnostic.takeDraw(0,RtxMaterial::Blend,false));
    CHECK_FALSE(diagnostic.takeFailure(0,RtxMaterial::Blend));
    for (auto material:{RtxMaterial::Blend,RtxMaterial::Cutout,RtxMaterial::Entity}) {
        CHECK(diagnostic.takeFailure(3,material));
        CHECK_FALSE(diagnostic.takeFailure(3,material));
        // A prior failure must not suppress successful submission evidence later.
        CHECK(diagnostic.takeDraw(3,material,false));
        CHECK_FALSE(diagnostic.takeDraw(3,material,false));
        CHECK(diagnostic.takeDraw(3,material,true));
        CHECK_FALSE(diagnostic.takeDraw(3,material,true));
    }
    // Switching back to an earlier option or rebuilding GPU resources does not rearm.
    CHECK_FALSE(diagnostic.takeDraw(3,RtxMaterial::Blend,false));
    CHECK_FALSE(diagnostic.takeDraw(3,RtxMaterial::Blend,true));
    CHECK(diagnostic.takeDraw(4,RtxMaterial::Blend,false));
    CHECK(diagnostic.takeFailure(4,RtxMaterial::Blend));
    diagnostic.clear();
    CHECK(diagnostic.takeDraw(4,RtxMaterial::Blend,false));
    CHECK(diagnostic.takeFailure(4,RtxMaterial::Blend));
}

TEST_CASE("Muzzle material resolution distinguishes absent info from absent native material") {
    CHECK(materialResolution(false,false)==MaterialResolution::MissingInfo);
    CHECK(materialResolution(false,true)==MaterialResolution::MissingInfo);
    CHECK(materialResolution(true,false)==MaterialResolution::MissingNative);
    CHECK(materialResolution(true,true)==MaterialResolution::Resolved);
    CHECK(resolutionName(MaterialResolution::MissingInfo)=="missing-info");
    CHECK(resolutionName(MaterialResolution::MissingNative)=="missing-native");
    CHECK(resolutionName(MaterialResolution::Resolved)=="resolved");
}

TEST_CASE("Muzzle resolution diagnostic is once per world, not per gun or backend reload") {
    ResolutionDiagnostic diagnostic;
    CHECK_FALSE(diagnostic.take(0));
    CHECK(diagnostic.take(3));
    for (int reload=0;reload<10;++reload) CHECK_FALSE(diagnostic.take(3));
    CHECK_FALSE(diagnostic.take(0));
    CHECK_FALSE(diagnostic.take(3));
    CHECK(diagnostic.take(4));
    CHECK_FALSE(diagnostic.take(4));
}

TEST_CASE("Muzzle diagnostic names identify the approved native entity layers") {
    CHECK(std::string_view(BackgroundMaterial)=="entity_alphablend");
    CHECK(std::string_view(EnergyMaterial)=="charged_creeper");
    CHECK(std::string_view(materialName(false))=="entity_alphablend");
    CHECK(std::string_view(materialName(true))=="charged_creeper");
}

TEST_CASE("Muzzle entity materials select switchable group rather than unresolved common placeholders") {
    struct Groups {
        static int& common() { static int value=1; return value; }
        static int& switchable() { static int value=2; return value; }
    };
    CHECK(&materialGroup<Groups>()==&Groups::switchable());
    CHECK(&materialGroup<Groups>()!=&Groups::common());
    CHECK(std::string_view(MaterialGroupName)=="switchable");
}

TEST_CASE("Muzzle energy UV animation is Java's fixed whole-tile offset, never a time scroll") {
    auto background=uvAnimation(false),energy=uvAnimation(true);
    CHECK(background==std::array<float,4>{0,0,1,1});
    CHECK(energy==std::array<float,4>{1,1,1,1});
    // Both scales stay one: full texture, not UV collapse or a second size ramp.
    for (float u:{0.f,.25f,.75f}) {
        CHECK(u*energy[2]+energy[0]==u+1.f);
        CHECK(u*background[2]+background[0]==u);
    }
}
