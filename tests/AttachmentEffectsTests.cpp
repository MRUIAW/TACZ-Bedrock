#include <doctest/doctest.h>
#include "gun/AttachmentEffects.h"
#include "gun/AttachmentCommand.h"
#include "pack/AttachmentEffects.h"

using namespace tacz;
namespace {
class EffectsPack final : public pack::PackSource {
public:
    std::string label="effects";
    std::map<std::string,std::string> files{
        {"gunpack.meta.json",R"({"namespace":"test","name":"Effects","version":"1"})"},
        {"data/test/index/attachments/mag.json",R"({"type":"extended_mag","data":"test:mag"})"},
        {"data/test/data/attachments/mag.json",R"({"extended_mag_level":1})"}};
    std::string const& name() const override { return label; }
    std::vector<std::string> list(std::string_view prefix) const override {
        std::vector<std::string> out;
        for (auto const& [path,text]:files) if (path.starts_with(prefix)) out.push_back(path);
        return out;
    }
    std::optional<std::string> read(std::string_view path) const override {
        auto it=files.find(std::string(path)); return it==files.end() ? std::nullopt : std::optional(it->second);
    }
};
}
TEST_CASE("magazine data resolves only valid installed slots with exclusive precedence") {
    pack::GunPackRegistry packs; std::vector<std::unique_ptr<pack::PackSource>> sources;
    sources.push_back(std::make_unique<EffectsPack>()); packs.load(std::move(sources),[](auto const&){},[](auto const&){});
    pack::GunData data; gun::InstalledAttachments installed{};
    CHECK(pack::attachmentMagLevel(packs,data,installed)==0);
    installed[5]="test:mag"; CHECK(pack::attachmentMagLevel(packs,data,installed)==1);
    data.exclusiveAttachments={{"test:mag",{{"extended_mag_level",9}}}};
    CHECK(pack::attachmentMagLevel(packs,data,installed)==3);
    data.exclusiveAttachments={{"test:mag",nlohmann::json::object()}};
    CHECK(pack::attachmentMagLevel(packs,data,installed)==0);
    installed[0]="test:mag"; installed[5].clear(); CHECK_FALSE(pack::attachmentEffectData(packs,data,installed,0));
    installed[5]="test:unknown"; CHECK(pack::attachmentMagLevel(packs,data,installed)==0);
    installed={}; CHECK(pack::attachmentMagLevel(packs,data,installed)==0);
}
TEST_CASE("attachment capacity replaces base by clamped Java magazine level") {
    pack::GunData data; data.ammoAmount=30; data.extendedMagAmmoAmount=std::vector<int>{40,50,60};
    for (auto [level,expected]:std::vector<std::pair<int,int>>{{-1,30},{0,30},{1,40},{2,50},{3,60},{4,60}})
        CHECK(gun::attachmentCapacity(data,level)==expected);
    data.extendedMagAmmoAmount.reset(); CHECK(gun::attachmentCapacity(data,3)==30);
    data.extendedMagAmmoAmount=std::vector<int>{}; CHECK(gun::attachmentCapacity(data,3)==30);
}
TEST_CASE("scope default zoom and model FOV use first view and Java fallback") {
    auto none=gun::scopeView(nullptr,1.4f,45); CHECK(none.zoom==1.4f); CHECK(none.modelFov==45);
    pack::AttachmentDisplay display; display.zoom=std::vector<float>{4,8}; display.viewsFov=std::vector<float>{30,20};
    auto scope=gun::scopeView(&display,1.4f,45); CHECK(scope.zoom==4); CHECK(scope.modelFov==30);
    display.viewsFov.reset(); display.fov=65; CHECK(gun::scopeView(&display,1.4f,45).modelFov==65);
    display.zoom.reset(); CHECK(gun::scopeView(&display,1.4f,45).zoom==1);
    for (float bad:{-1.f,0.f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}) {
        display.zoom=std::vector<float>{bad}; display.fov=bad;
        auto safe=gun::scopeView(&display,1.4f,45); CHECK(safe.zoom==1); CHECK(safe.modelFov==45);
    }
    // Removing the scope returns the exact old values, with no normalization.
    for (float zoom:{1.f,1.25f,2.f}) for (float fov:{45.f,70.f,100.f}) {
        auto old=gun::scopeView(nullptr,zoom,fov); CHECK(old.zoom==zoom); CHECK(old.modelFov==fov);
    }
}
TEST_CASE("magazine exchange follows Java survival and requested creative semantics") {
    struct Row { bool creative; pack::FeedType feed; std::optional<int> dummy; int magazine,returned; std::optional<int> reserve; };
    for (auto row:std::vector<Row>{{true,pack::FeedType::Magazine,{},40,0,{}},
        {false,pack::FeedType::Magazine,{},0,35,{}},{false,pack::FeedType::Magazine,5,0,0,40},
        {false,pack::FeedType::Fuel,5,0,0,5},{false,pack::FeedType::Inventory,{},35,0,{}}}) {
        auto result=gun::exchangeMagazine(35,40,row.creative,row.feed,row.dummy);
        CHECK(result.magazine==row.magazine); CHECK(result.returned==row.returned); CHECK(result.dummy==row.reserve);
    }
    CHECK(gun::exchangeMagazine(0,40,true,pack::FeedType::Magazine,{}).magazine==40);
    CHECK(gun::exchangeMagazine(35,30,false,pack::FeedType::Magazine,5,20).dummy==20);
}
TEST_CASE("attachment multi slot transaction restores all touched ammo and attachment slots") {
    std::vector<gun::AttachmentSlotChange<int>> changes{{0,1,10},{1,2,20},{2,3,30},{3,4,40}};
    for (int fail=-1;fail<4;++fail) {
        std::array<int,4> slots{1,2,3,4}; bool failed=false;
        auto result=gun::commitAttachmentChanges(changes,[&](int slot,int value) {
            slots[slot]=value;
            if (slot==fail && !failed) { failed=true; throw false; }
        },[&](int slot,int value) { return slots[slot]==value; });
        CHECK(result==(fail<0 ? gun::AttachmentCommit::Committed : gun::AttachmentCommit::RolledBack));
        CHECK(slots==(fail<0 ? std::array<int,4>{10,20,30,40} : std::array<int,4>{1,2,3,4}));
    }
}
