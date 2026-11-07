#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <numeric>
#include "gun/UnloadAmmo.h"
#include "lua/GunLogic.h"
#include "model/FunctionalBones.h"
#include "pack/GunPackParser.h"
#include "pack/PackItems.h"

using namespace tacz;
namespace {
struct CompatSource final : pack::PackSource {
    std::string label = "compat-120 synthetic";
    std::map<std::string, std::string> files;
    std::string const& name() const override { return label; }
    std::vector<std::string> list(std::string_view prefix) const override {
        std::vector<std::string> out;
        for (auto const& [path, text] : files) if (path.starts_with(prefix)) out.push_back(path);
        return out;
    }
    std::optional<std::string> read(std::string_view path) const override {
        if (path == "gunpack.meta.json") return R"({"namespace":"tacz"})";
        auto it = files.find(std::string(path));
        return it == files.end() ? std::nullopt : std::optional{it->second};
    }
};
std::filesystem::path newPack() {
    return std::filesystem::path(TACZ_PROJECT_DIR) / "_reference/TACZ-1.2.0/src/main/resources/assets/tacz/custom/tacz_default_gun";
}
std::string newScript(std::string const& name) {
    std::ifstream file(newPack() / ("data/tacz/scripts/" + name + ".lua"), std::ios::binary);
    REQUIRE(file.good());
    return {std::istreambuf_iterator<char>(file), {}};
}
pack::GunPackRegistry scriptRegistry(std::string const& name, std::string script) {
    auto source = std::make_unique<CompatSource>();
    source->files["data/tacz/scripts/" + name + ".lua"] = std::move(script);
    std::vector<std::unique_ptr<pack::PackSource>> sources; sources.push_back(std::move(source));
    pack::GunPackRegistry registry;
    registry.load(std::move(sources), [](auto const&) {}, [](auto const&) {});
    return registry;
}
}

TEST_CASE("1.2 xmag actual script empty reload queries bolt, open bolt has no fake chamber") {
    auto registry = scriptRegistry("xmag_reload_logic", newScript("xmag_reload_logic"));
    std::vector<std::string> warnings;
    lua::GunLogic logic(registry, [&](auto const& w) { warnings.push_back(w); });
    pack::GunData data;
    data.script = pack::ResourceId{"tacz", "xmag_reload_logic"};
    for (auto prefix : {"reload_", "empty_"}) for (auto level : {"", "xmag_1_", "xmag_2_", "xmag_3_"}) {
        data.scriptParam[std::string(prefix) + level + "feed"] = .1;
        data.scriptParam[std::string(prefix) + level + "cooldown"] = .2;
    }
    for (auto bolt : {pack::Bolt::ManualAction, pack::Bolt::ClosedBolt, pack::Bolt::OpenBolt}) {
        data.bolt = bolt;
        lua::ScriptApi api; api.data = &data; api.gunId = {"tacz", "fixture"}; api.maxAmmo = 30;
        api.needCheckAmmo = false; api.reloadState = gun::ReloadStateType::EmptyFeeding;
        CHECK(api.getBoltByInt() == (bolt == pack::Bolt::ManualAction ? 1 : bolt == pack::Bolt::ClosedBolt ? 2 : 3));
        CHECK(logic.startReload(api) == lua::ReloadStartResult::Started);
        api.reloadTimeMs = 150;
        CHECK(logic.tickReload(api).type == gun::ReloadStateType::EmptyFinishing);
        CHECK(api.ammo.magazine == (bolt == pack::Bolt::OpenBolt ? 30 : 29));
        CHECK(api.ammo.barrel == (bolt != pack::Bolt::OpenBolt));
    }
    data.bolt.reset(); lua::ScriptApi unknown; unknown.data = &data;
    CHECK(unknown.getBoltByInt() == 0);
    CHECK(warnings.empty());
}

TEST_CASE("1.2 unload API is callable from M870 M1897 Taurus actual reload scripts on both sides") {
    for (auto name : {"m870", "m1897", "taurus943"}) {
        std::ifstream file(newPack() / (std::string("data/tacz/data/guns/") + name + "_data.json"));
        REQUIRE(file.good());
        std::string text{std::istreambuf_iterator<char>(file), {}};
        auto data = pack::parseGunData(pack::parseJsonText(text));
        REQUIRE(data.script);
        auto registry = scriptRegistry(data.script->path, newScript(data.script->path));
        data.scriptParam["unload_time"] = .01;
        data.scriptParam["unload_amount"] = -1;
        for (bool server : {false, true}) {
            std::vector<std::string> warnings;
            lua::GunLogic logic(registry, [&](auto const& w) { warnings.push_back(w); });
            lua::ScriptApi api; api.data = &data; api.gunId = {"tacz", name}; api.maxAmmo = data.ammoAmount;
            api.ammo = {2, true}; api.reloadState = gun::ReloadStateType::EmptyFeeding;
            int calls = 0, returned = 0;
            if (server) api.unload = [&](lua::ScriptApi& a, int barrel, int amount) {
                ++calls;
                return gun::unloadAmmo(a.ammo, a.bolt(), barrel, amount, false, true, true, a.dummyAmmo,
                    [&](int n) { returned += n; return n; });
            };
            CHECK(logic.startReload(api) == lua::ReloadStartResult::Started);
            api.reloadTimeMs = 10;
            auto result = logic.tickReload(api);
            if (server) {
                CHECK(calls == 1); CHECK(returned >= 2); CHECK(api.ammo.magazine == 0);
                api.reloadState = result.type;
                api.reloadTimeMs = 20; logic.tickReload(api);
                CHECK(calls == 1); // script settlement must not duplicate returns
            } else {
                CHECK(api.ammo.magazine == 2); CHECK(api.ammo.barrel);
            }
            CHECK(warnings.empty());
        }
    }
}

TEST_CASE("Unload parameters chamber counts no-return branches dummy and partial native failures") {
    auto none = std::optional<int>{};
    auto give = [](int n) { return n; };
    for (int barrel : {-1, 0, 1, 2}) for (int amount : {-2, -1, 0, 3, 100}) {
        gun::GunAmmo ammo{10, true};
        int n = gun::unloadAmmo(ammo, pack::Bolt::ClosedBolt, barrel, amount, false, true, true, none, give);
        if (barrel < 0 || barrel > 1 || amount < -1) { CHECK(n == 0); CHECK(ammo == gun::GunAmmo{10,true}); }
        else {
            CHECK(n == (amount == -1 ? 10 : std::min(amount,10)) + barrel);
            CHECK(ammo.magazine + int(ammo.barrel) + n == 11);
        }
    }
    for (bool inventory : {false,true}) for (bool returnAmmo : {false,true}) {
        gun::GunAmmo ammo{5,true}; int calls = 0;
        int n = gun::unloadAmmo(ammo,pack::Bolt::OpenBolt,1,-1,inventory,returnAmmo,true,none,
            [&](int n) { ++calls; return n; });
        CHECK(n == (inventory ? 0 : 5)); CHECK(ammo.barrel); // raw fake barrel never counts
        CHECK(calls == (!inventory && returnAmmo ? 1 : 0));
    }
    gun::GunAmmo ammo{5,true};
    CHECK(gun::unloadAmmo(ammo,pack::Bolt::ManualAction,1,-1,false,true,false,none,give) == 0);
    CHECK(ammo == gun::GunAmmo{5,true}); // unknown physical ammo cannot be destroyed
    std::optional<int> dummy = 7;
    CHECK(gun::unloadAmmo(ammo,pack::Bolt::ManualAction,1,-1,false,true,false,dummy,give) == 6);
    CHECK(dummy == 13); CHECK(ammo == gun::GunAmmo{0,false});
    ammo={5,true}; dummy=7;
    CHECK(gun::unloadAmmo(ammo,pack::Bolt::ClosedBolt,1,-1,false,true,false,dummy,give,10) == 6);
    CHECK(dummy == 10); // Java MaxDummyAmmo clamp (virtual overflow intentionally discarded)
    ammo={5,true};
    CHECK(gun::unloadAmmo(ammo,pack::Bolt::ClosedBolt,1,-1,false,false,false,dummy,give) == 6);
    CHECK(dummy == 10); // creative / infinite / fuel do not return even dummy rounds
    ammo={5,true};
    CHECK(gun::unloadAmmo(ammo,pack::Bolt::ClosedBolt,1,-1,false,true,true,none,[](int){return 3;}) == 3);
    CHECK(ammo == gun::GunAmmo{2,true}); // failed drop/creation keeps unreturned rounds
    pack::GunData data; lua::ScriptApi api; api.data=&data; api.ammo={5,true};
    CHECK(api.unloadAmmo(1,-1) == 0); CHECK(api.ammo == gun::GunAmmo{5,true});
}

TEST_CASE("Unload physical conservation across full inventory multi-stack and distinct AmmoId") {
    for (auto slots : {std::vector<pack::AmmoSlot>{{64,false},{64,false}},
                       std::vector<pack::AmmoSlot>{{60,true},{50,true},{0,false}},
                       std::vector<pack::AmmoSlot>{{10,false},{0,false},{0,false}}}) {
        auto before = slots;
        int dropped=0, inserted=0;
        gun::GunAmmo ammo{150,true}; std::optional<int> dummy;
        int n=gun::unloadAmmo(ammo,pack::Bolt::ClosedBolt,1,-1,false,true,true,dummy,[&](int count) {
            for (int chunk : pack::splitAmmo(count,64)) {
                auto plan=pack::planAmmoInsertion(slots,chunk,64);
                for (size_t i=0;i<slots.size();++i) if (plan.additions[i]) {
                    slots[i].count+=plan.additions[i]; slots[i].compatible=true; inserted+=plan.additions[i];
                }
                dropped+=plan.remaining;
            }
            return inserted+dropped;
        });
        CHECK(n==151); CHECK(n==inserted+dropped); CHECK(ammo==gun::GunAmmo{0,false});
        for (size_t i=0;i<slots.size();++i) {
            CHECK(slots[i].count<=64);
            if (!before[i].compatible && before[i].count) CHECK(slots[i].count==before[i].count);
        }
    }
}

TEST_CASE("Unload Lua bridge validates parameters and suppresses creative infinite fuel physical returns") {
    auto registry=scriptRegistry("unload_fixture", R"(return {tick_reload=function(a)
        assert(a:unloadAmmo(2,-1)==0)
        assert(a:unloadAmmo(-1,-1)==0)
        assert(a:unloadAmmo(1,-2)==0)
        local count=a:unloadAmmo(1,-1)
        if a:useInventoryAmmo() then assert(count==0) else assert(count==6) end
        return NOT_RELOADING,-1
    end})");
    for (auto type : {pack::FeedType::Magazine,pack::FeedType::Fuel,pack::FeedType::Inventory})
        for (bool creative : {false,true}) for (bool infinite : {false,true}) {
            pack::GunData data; data.script=pack::ResourceId{"tacz","unload_fixture"};
            data.bolt=pack::Bolt::ClosedBolt; data.reload.type=type; data.reload.infinite=infinite;
            lua::ScriptApi api; api.data=&data; api.ammo={5,true}; api.needCheckAmmo=!creative;
            int returned=0;
            api.unload=[&](lua::ScriptApi& a,int barrel,int amount) {
                return gun::unloadAmmo(a.ammo,a.bolt(),barrel,amount,a.useInventoryAmmo(),
                    a.needCheckAmmo && !data.reload.infinite && data.reload.type!=pack::FeedType::Fuel,
                    true,a.dummyAmmo,[&](int n) {returned+=n; return n;});
            };
            std::vector<std::string> warnings;
            lua::GunLogic logic(registry,[&](auto const& w) {warnings.push_back(w);});
            CHECK(logic.tickReload(api).type==gun::ReloadStateType::NotReloading);
            CHECK(warnings.empty());
            CHECK(returned==(!creative && !infinite && type==pack::FeedType::Magazine ? 6 : 0));
            CHECK(api.ammo.magazine==(type==pack::FeedType::Inventory ? 5 : 0));
        }
}

TEST_CASE("SoundData object validates like Java and keeps legacy string/fallback untouched") {
    auto old=pack::parseGunDisplay(pack::parseJsonText(R"({"sounds":{"shoot":"tacz:shoot","inspect":"","reload":null}})"));
    CHECK(old.sounds.at("shoot")==pack::ResourceId{"tacz","shoot"});
    CHECK(old.soundData.empty()); CHECK_FALSE(old.sounds.contains("inspect")); CHECK_FALSE(old.sounds.contains("reload"));
    auto display=pack::parseGunDisplay(pack::parseJsonText(R"({"sounds":{
        "shoot":{"id":"tacz:shoot","volume":2,"pitch":0.5,"volume_random_range":0.25,"pitch_random_range":1},
        "reload":{"id":"minecraft:block.note_block.harp"},"dry_fire":{"id":"tacz:dry_fire","volume":"0"}}})"));
    CHECK(display.sounds.at("reload")==pack::ResourceId{"minecraft","block.note_block.harp"});
    auto const& fallback=display.soundData.at("reload");
    CHECK_FALSE(fallback.volume); CHECK_FALSE(fallback.pitch);
    CHECK(fallback.resolveVolume(.7f,.1f)==.7f); CHECK(fallback.resolvePitch(1.5f,.9f)==1.5f);
    auto const& sound=display.soundData.at("shoot");
    for (float unit : {0.f,.25f,.5f,.75f,1.f}) {
        CHECK(sound.resolveVolume(99,unit)==doctest::Approx(2+(unit*2-1)*.25f));
        CHECK(sound.resolvePitch(99,unit)==doctest::Approx(std::max(.0001f,.5f+(unit*2-1))));
    }
    CHECK(display.soundData.at("dry_fire").resolveVolume(1,.5)==0);
    for (auto bad : {R"({})",R"({"id":3})",R"({"id":"tacz:x","volume":-1})",R"({"id":"tacz:x","pitch":0})",
        R"({"id":"tacz:x","volume_random_range":-1})",R"({"id":"tacz:x","pitch_random_range":-1})",
        R"({"id":"tacz:x","volume":null})",R"({"id":"tacz:x","pitch":{}})"}) {
        auto j=nlohmann::json::object(); j["sounds"]["shoot"]=pack::parseJsonText(bad);
        CHECK_THROWS_AS(pack::parseGunDisplay(j),pack::ParseError);
    }
}

TEST_CASE("Constraint 1.2 abs coefficients before max and same nonnegative legacy values") {
    auto model=model::parseGeoModel(pack::parseJsonText(R"({"format_version":"1.12.0","minecraft:geometry":[{"description":{"texture_width":16,"texture_height":16},
        "bones":[{"name":"constraint","pivot":[0,0,0]}]}]})"));
    for (float sign : {-1.f,1.f}) {
        animation::Pose source,pose;
        source["constraint"].translation=sign*glm::vec3(.2f,.3f,.4f)/16.f;
        source["constraint"].rotation=glm::radians(sign*glm::vec3(10,20,30));
        animation::compose(source,pose,false);
        auto c=model::constraintTransform(model,pose);
        for (int i=0;i<3;++i) {
            CHECK(c.translationCoefficient[i]==doctest::Approx(.2f+i*.1f));
            CHECK(c.rotationCoefficient[i]==doctest::Approx(10+10*i));
        }
        animation::Pose second; second["constraint"].translation=glm::vec3(-.5f)/16.f;
        second["constraint"].rotation=glm::radians(glm::vec3(-25));
        animation::compose(second,pose,true); c=model::constraintTransform(model,pose);
        CHECK(c.translationCoefficient.x==doctest::Approx(.5f));
        CHECK(c.rotationCoefficient.x==doctest::Approx(25)); CHECK(c.rotationCoefficient.z==doctest::Approx(30));
        // Direct pose/transition consumers must not wrap a negative rotation to 350.
        c=model::constraintTransform(model,source);
        CHECK(c.rotationCoefficient.x==doctest::Approx(10)); CHECK(c.translationCoefficient.x==doctest::Approx(.2));
    }
}

TEST_CASE("All 1.1.8 nonnegative constraint samples retain the old listener results") {
    auto directory=std::filesystem::path(TACZ_DEFAULT_PACK_DIR)/"assets/tacz/animations";
    size_t checked=0;
    for (auto const& file : std::filesystem::recursive_directory_iterator(directory)) {
        if (!file.is_regular_file() || file.path().extension()!=".json") continue;
        std::ifstream input(file.path()); std::string text{std::istreambuf_iterator<char>(input),{}};
        auto clips=animation::parseAnimationFile(pack::parseJsonText(text));
        for (auto const& [name,clip] : clips) for (auto const& channel : clip.channels) {
            if (channel.bone!="constraint" || channel.type==animation::ChannelType::Scale) continue;
            for (int step=0;step<=20;++step) {
                auto value=channel.evaluate(clip.duration*step/20);
                if (glm::any(glm::lessThan(value,glm::vec3(0)))) continue;
                animation::Pose source,target;
                if (channel.type==animation::ChannelType::Rotation) source["constraint"].rotation=value;
                else source["constraint"].translation=value;
                animation::compose(source,target,false);
                auto actual=channel.type==animation::ChannelType::Rotation ? *target["constraint"].rotation : *target["constraint"].translation;
                for (int i=0;i<3;++i) {
                    float old=channel.type==animation::ChannelType::Rotation ? glm::radians(model::positiveDegrees(value[i])) : value[i];
                    CHECK(actual[i]==doctest::Approx(old));
                }
                ++checked;
            }
        }
    }
    CHECK(checked>0);
}

TEST_CASE("Empty sound particle keyframes do not fail animation parsing (report-only existing behavior)") {
    auto clips=animation::parseAnimationFile(pack::parseJsonText(R"({"animations":{"empty":{
        "sound_effects":{"0":{},"1":[],"2":null,"3":{"effect":""}},
        "particle_effects":{"0":{},"1":[],"2":null,"3":{"effect":""}}}}})"));
    REQUIRE(clips.contains("empty")); CHECK(clips.at("empty").sounds.empty()); CHECK(clips.at("empty").channels.empty());
    CHECK(clips.at("empty").duration==3); // existing sound timeline behavior is intentionally unchanged
}
