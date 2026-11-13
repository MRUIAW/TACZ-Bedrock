#include <doctest/doctest.h>
#include "nbt/AdminGunEdit.h"
#include "gun/InventoryAmmoRules.h"
#include "pack/ItemTooltip.h"
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace tacz;
namespace a=nbt::admin;
namespace {
bool edit(nlohmann::json& tag,a::Field field,std::int64_t value) {
    return a::applyEdit(tag,field,value,[](auto& data,std::string_view key,int n) { data[std::string(key)]=n; });
}
std::string source(char const* path) {
    std::ifstream in(std::filesystem::path(TACZ_PROJECT_DIR)/path);
    return {std::istreambuf_iterator<char>(in),{}};
}
}
TEST_CASE("Admin integer edits reject negatives and Java int overflow without mutation") {
    for (auto field:{a::Field::DummyAmmo,a::Field::HideFlags}) {
        for (std::int64_t value:{INT64_MIN,-2147483649LL,-1LL,2147483648LL,INT64_MAX}) {
            nlohmann::json tag={{"GunId","tacz:ak47"},{"DummyAmmo",7},{"HideFlags",3}};
            auto before=tag;
            CHECK_FALSE(a::makeEdit(field,value)); CHECK_FALSE(edit(tag,field,value)); CHECK(tag==before);
        }
    }
}
TEST_CASE("Admin writes zero and INT_MAX as Int values and preserves all unrelated NBT") {
    nlohmann::json initial={{"GunId","tacz:ak47"},{"MaxDummyAmmo",2},{"GunCurrentAmmoCount",17},
        {"HeatAmount",12.5},{"display",{{"Name","custom"},{"Lore",{"keep"}}}},
        {"Attachment",{{"scope","test:scope"}}},{"HideFlags",5},{"DummyAmmo",9}};
    for (auto field:{a::Field::DummyAmmo,a::Field::HideFlags}) for (int value:{0,1,30,2147483647}) {
        auto tag=initial; auto update=a::makeEdit(field,value); REQUIRE(update);
        CHECK(edit(tag,field,value)); CHECK(tag.at(std::string(update->key))==value);
        CHECK(tag.at(std::string(update->key)).is_number_integer());
        auto expected=initial; expected[std::string(update->key)]=value;
        CHECK(tag==expected); CHECK(tag["MaxDummyAmmo"]==2);
    }
}
TEST_CASE("Admin edits create tags replace prior numeric encodings and compose without loss") {
    nlohmann::json tag={{"GunId","tacz:ak47"},{"HideFlags",1.75}};
    CHECK(edit(tag,a::Field::DummyAmmo,0)); CHECK(tag.contains("DummyAmmo")); CHECK(tag["DummyAmmo"]==0);
    CHECK(edit(tag,a::Field::HideFlags,63)); CHECK(tag["HideFlags"].is_number_integer());
    CHECK(edit(tag,a::Field::DummyAmmo,2147483647)); CHECK(tag["HideFlags"]==63);
    CHECK(edit(tag,a::Field::HideFlags,0)); CHECK(tag["DummyAmmo"]==2147483647);
    CHECK(tag["GunId"]=="tacz:ak47"); CHECK_FALSE(tag.contains("MaxDummyAmmo"));
}
TEST_CASE("Admin HideFlags edit drives existing tooltip filtering for each Java bit") {
    pack::GunPackRegistry packs;
    std::vector<std::unique_ptr<pack::PackSource>> sources;
    sources.push_back(pack::openFolderPack(std::filesystem::path(TACZ_DEFAULT_PACK_DIR)));
    packs.load(std::move(sources),[](auto const&){},[](auto const&){});
    pack::ItemIdentity ak{pack::ItemKind::Gun,{"tacz","ak47"}};
    std::vector<std::string> sections={"从雨林","7.62x39","经验等级","护甲穿透","按下 Z","默认枪械包"};
    for (int mask:{0,1,2,4,8,16,32,63,64,2147483647}) {
        nlohmann::json tag={{"GunId","tacz:ak47"}}; REQUIRE(edit(tag,a::Field::HideFlags,mask));
        pack::TooltipState state; state.hideFlags=tag["HideFlags"].get<unsigned>();
        auto tooltip=pack::buildItemTooltip(packs,ak,"zh_CN",state);
        for (unsigned bit=0;bit<sections.size();++bit)
            CHECK((tooltip.text().find(sections[bit])!=std::string::npos)==((mask&(1<<bit))==0));
        CHECK(tooltip.ammoIcon.has_value()==((mask&2)==0));
    }
}
TEST_CASE("Admin DummyAmmo zero selects virtual reserve and reload consumes the edited value") {
    for (int amount:{0,1,30,2147483647}) {
        nlohmann::json tag={{"MaxDummyAmmo",2}}; REQUIRE(edit(tag,a::Field::DummyAmmo,amount));
        std::optional<int> dummy=tag["DummyAmmo"].get<int>();
        CHECK(gun::reserveAmmoCount(true,dummy,999)==amount);
        int extracted=gun::extractDummyAmmo(*dummy,30,std::nullopt);
        CHECK(extracted==std::min(amount,30)); CHECK(*dummy==amount-extracted);
        CHECK(tag["MaxDummyAmmo"]==2);
    }
}
TEST_CASE("Admin command production wiring retains selectors permission and existing inventory synchronization") {
    auto commands=source("src-server/server/ServerProbe.cpp");
    CHECK(commands.find("CommandPermissionLevel::GameDirectors")!=std::string::npos);
    CHECK(commands.find("CommandSelector<Actor> target; int value;")!=std::string::npos);
    CHECK(commands.find(".text(dummy ? \"dummy\" : \"hide_tooltip_part\")")!=std::string::npos);
    CHECK(commands.find("nbt::admin::makeEdit(field,params.value)")<commands.find("params.target.results(origin)"));
    CHECK(commands.find("nbt::editMainHandGun(*target,field,params.value)")!=std::string::npos);
    CHECK(commands.find("output.mSuccessCount=modified")!=std::string::npos);
    CHECK(commands.find("no living target holding a gun matched")!=std::string::npos);
    auto adapter=source("src/nbt/GunItem.cpp");
    CHECK(adapter.find("!target.isAlive()")!=std::string::npos);
    CHECK(adapter.find("target.hasCategory(ActorCategory::Mob)")!=std::string::npos);
    CHECK(adapter.find("item.isNull() || !readGun(item)")!=std::string::npos);
    CHECK(adapter.find("auto tag=item.mUserData->clone()")!=std::string::npos);
    CHECK(adapter.find("admin::applyEdit(*tag,field,value")!=std::string::npos);
    CHECK(adapter.find("data[std::string(key)]=IntTag{amount}")!=std::string::npos);
    CHECK(adapter.find("commitSelectedGunItem(player,item,reason)")!=std::string::npos);
    CHECK(adapter.find("commitSelectedGunItem(*player,item,\"admin-gun-edit\")")!=std::string::npos);
    CHECK(adapter.find("model::writeServerInventorySlot")!=std::string::npos);
    CHECK(adapter.find("recordSentInventorySlot")!=std::string::npos);
    CHECK(adapter.find("target.setCarriedItem(item)")!=std::string::npos);
    CHECK(adapter.find("static_cast<Mob&>(target).sendInventory(false)")!=std::string::npos);
    CHECK(source("src-client/client/ui/GunHud.cpp").find("gun->dummyAmmo")!=std::string::npos);
    CHECK(source("src/nbt/InventoryAmmo.h").find("if (item.dummyAmmo) return gun::extractDummyAmmo")!=std::string::npos);
}
