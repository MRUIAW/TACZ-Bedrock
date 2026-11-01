#include <ostream>
#include <doctest/doctest.h>
#include "model/MuzzleMaterialDiagnostics.h"

using namespace tacz::model::muzzle;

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

TEST_CASE("Muzzle diagnostic names identify unchanged attempts, not unverified replacements") {
    CHECK(std::string_view(BackgroundMaterial)=="entity_alphablend");
    CHECK(std::string_view(EnergyMaterial)=="charged_creeper");
}
