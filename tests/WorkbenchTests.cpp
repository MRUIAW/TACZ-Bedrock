#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "gun/WorkbenchCraft.h"
#include "pack/GunPackLoader.h"
#include "pack/GunPackParser.h"
#include "pack/WorkbenchData.h"

using namespace tacz;
namespace wb = tacz::gun::workbench;

namespace {

class MemoryPack final : public pack::PackSource {
public:
    MemoryPack(std::string name, std::map<std::string, std::string> files)
        : mName(std::move(name)), mFiles(std::move(files)) {}

    [[nodiscard]] std::string const& name() const override { return mName; }

    [[nodiscard]] std::vector<std::string> list(std::string_view prefix) const override {
        std::vector<std::string> out;
        for (auto const& [k, _] : mFiles) {
            if (k.starts_with(prefix)) out.push_back(k);
        }
        return out;
    }

    [[nodiscard]] std::optional<std::string> read(std::string_view path) const override {
        auto it = mFiles.find(std::string(path));
        if (it == mFiles.end()) return std::nullopt;
        return it->second;
    }

    [[nodiscard]] bool contains(std::string_view path) const override {
        return mFiles.contains(std::string(path));
    }

private:
    std::string                        mName;
    std::map<std::string, std::string> mFiles;
};

#ifdef TACZ_PROJECT_DIR
pack::GunPackRegistry const& defaultPack120() {
    static pack::GunPackRegistry packs = [] {
        pack::GunPackRegistry reg;
        std::error_code ec;
        auto const refBase = std::filesystem::canonical(std::filesystem::path(TACZ_PROJECT_DIR) / "_reference", ec);
        auto const root = (ec ? (std::filesystem::path(TACZ_PROJECT_DIR) / "_reference") : refBase)
                        / "TACZ-1.2.0/src/main/resources/assets/tacz/custom/tacz_default_gun";
        std::vector<std::unique_ptr<pack::PackSource>> sources;
        sources.push_back(pack::openFolderPack(root));
        reg.load(std::move(sources), [](auto const&) {}, [](auto const&) {});
        return reg;
    }();
    return packs;
}
#endif

} // namespace

TEST_CASE("Workbench: Forge/Fabric/native tag mapping and Java->Bedrock item remapping") {
    auto logs = wb::resolveTag("minecraft:logs");
    REQUIRE(logs.nativeTag);
    CHECK(*logs.nativeTag == "minecraft:logs");
    CHECK_FALSE(logs.items.empty());

    auto planks = wb::resolveTag("minecraft:planks");
    REQUIRE(planks.nativeTag);
    CHECK(*planks.nativeTag == "minecraft:planks");

    auto wool = wb::resolveTag("minecraft:wool");
    REQUIRE(wool.nativeTag);
    CHECK(*wool.nativeTag == "minecraft:wool");

    // All 16 default-pack Forge tags + 1.1.8 netherite_scrap + c:* aliases
    struct MappingCase {
        char const* tag;
        char const* expectedItem;
    };
    MappingCase const cases[] = {
        {"forge:ingots/iron", "minecraft:iron_ingot"},
        {"c:iron_ingots", "minecraft:iron_ingot"},
        {"forge:ingots/gold", "minecraft:gold_ingot"},
        {"forge:ingots/copper", "minecraft:copper_ingot"},
        {"forge:ingots/netherite", "minecraft:netherite_ingot"},
        {"forge:nuggets/iron", "minecraft:iron_nugget"},
        {"forge:gems/diamond", "minecraft:diamond"},
        {"forge:gems/amethyst", "minecraft:amethyst_shard"},
        {"forge:gems/lapis", "minecraft:lapis_lazuli"},
        {"forge:gems/quartz", "minecraft:quartz"},
        {"forge:dusts/redstone", "minecraft:redstone"},
        {"forge:dusts/glowstone", "minecraft:glowstone_dust"},
        {"forge:gunpowder", "minecraft:gunpowder"},
        {"forge:leather", "minecraft:leather"},
        {"forge:rods/blaze", "minecraft:blaze_rod"},
        {"forge:rods/wooden", "minecraft:stick"},
        {"forge:ores/netherite_scrap", "minecraft:ancient_debris"},
    };
    for (auto const& c : cases) {
        auto resolved = wb::resolveTag(c.tag);
        CHECK_FALSE(resolved.nativeTag.has_value());
        CHECK(std::find(resolved.items.begin(), resolved.items.end(), c.expectedItem) != resolved.items.end());
    }

    auto glass = wb::resolveTag("forge:glass");
    CHECK(glass.items.size() >= 18);
    CHECK(std::find(glass.items.begin(), glass.items.end(), "minecraft:glass") != glass.items.end());
    CHECK(std::find(glass.items.begin(), glass.items.end(), "minecraft:tinted_glass") != glass.items.end());
    CHECK(std::find(glass.items.begin(), glass.items.end(), "minecraft:blue_stained_glass") != glass.items.end());

    // Native tag matching vs fallback item matching
    pack::RecipeMaterial logMat{{{true, "minecraft:logs"}}, 4};
    CHECK(wb::matchesMaterial(logMat, "minecraft:pale_oak_log", [](std::string const& t) { return t == "minecraft:logs"; }));
    CHECK(wb::matchesMaterial(logMat, "minecraft:oak_log", [](std::string const&) { return false; }));
    CHECK_FALSE(wb::matchesMaterial(logMat, "minecraft:stone", [](std::string const&) { return false; }));

    // Multi-option material (array of item/tag)
    pack::RecipeMaterial multiMat{{{false, "minecraft:iron_ingot"}, {true, "forge:ingots/gold"}}, 2};
    CHECK(wb::matchesMaterial(multiMat, "minecraft:iron_ingot", [](auto const&) { return false; }));
    CHECK(wb::matchesMaterial(multiMat, "minecraft:gold_ingot", [](auto const&) { return false; }));
    CHECK_FALSE(wb::matchesMaterial(multiMat, "minecraft:diamond", [](auto const&) { return false; }));

    CHECK(wb::mapJavaItemToBedrock("minecraft:nether_quartz") == "minecraft:quartz");
    CHECK(wb::mapJavaItemToBedrock("iron_ingot") == "minecraft:iron_ingot");
}

TEST_CASE("Workbench: RecipeFilter whitelist, blacklist, regex, and multi-pack merge semantics") {
    auto f1 = pack::parseRecipeFilter(pack::parseJsonText(R"({
        "whitelist": ["^tacz:gun/.*$", "custom:special"],
        "blacklist": ["tacz:gun/test"]
    })"));
    CHECK(f1.contains(*pack::ResourceId::parse("tacz:gun/ak47")));
    CHECK(f1.contains(*pack::ResourceId::parse("custom:special")));
    CHECK_FALSE(f1.contains(*pack::ResourceId::parse("tacz:gun/test")));
    CHECK_FALSE(f1.contains(*pack::ResourceId::parse("tacz:ammo/9mm")));

    auto f2 = pack::parseRecipeFilter(pack::parseJsonText(R"({
        "whitelist": ["^tacz:ammo/.*$"],
        "blacklist": ["^tacz:gun/rpg.*$"]
    })"));
    f1.merge(f2);
    CHECK(f1.contains(*pack::ResourceId::parse("tacz:gun/ak47")));
    CHECK(f1.contains(*pack::ResourceId::parse("tacz:ammo/9mm")));
    CHECK_FALSE(f1.contains(*pack::ResourceId::parse("tacz:gun/rpg7")));
    CHECK_FALSE(f1.contains(*pack::ResourceId::parse("tacz:gun/test")));

    // Empty whitelist allows everything except blacklist
    auto open = pack::parseRecipeFilter(pack::parseJsonText(R"({"blacklist": ["tacz:blocked"]})"));
    CHECK(open.contains(*pack::ResourceId::parse("other:anything")));
    CHECK_FALSE(open.contains(*pack::ResourceId::parse("tacz:blocked")));

    // Multi-pack merge inside GunPackRegistry
    std::vector<std::unique_ptr<pack::PackSource>> sources;
    sources.push_back(std::make_unique<MemoryPack>("pack_a", std::map<std::string, std::string>{
        {"gunpack.meta.json", R"({"namespace":"tacz"})"},
        {"data/tacz/recipe_filters/default.json", R"({"whitelist":["^tacz:gun/.*$"],"blacklist":["tacz:gun/a"]})"},
    }));
    sources.push_back(std::make_unique<MemoryPack>("pack_b", std::map<std::string, std::string>{
        {"gunpack.meta.json", R"({"namespace":"extra"})"},
        {"data/tacz/recipe_filters/default.json", R"({"whitelist":["^extra:.*$"],"blacklist":["tacz:gun/b"]})"},
    }));
    pack::GunPackRegistry reg;
    reg.load(std::move(sources), [](auto const&) {}, [](auto const&) {});
    auto const* merged = reg.recipeFilter({"tacz", "default"});
    REQUIRE(merged != nullptr);
    CHECK(merged->contains(*pack::ResourceId::parse("tacz:gun/ak47")));
    CHECK(merged->contains(*pack::ResourceId::parse("extra:foo")));
    CHECK_FALSE(merged->contains(*pack::ResourceId::parse("tacz:gun/a")));
    CHECK_FALSE(merged->contains(*pack::ResourceId::parse("tacz:gun/b")));
}

TEST_CASE("Workbench: Two-phase overlapping-material deduction planner never double-counts") {
    // 1) Overlapping same item: material 0 needs 3 iron, material 1 needs 4 iron.
    //    Player only has 6 iron across two slots -> MUST FAIL!
    std::vector<wb::InventorySlotSummary> slots6{{0, 4}, {1, 2}};
    auto matchAll = [](size_t, size_t) { return true; };
    auto need34   = [](size_t m) { return m == 0 ? 3 : 4; };
    auto failPlan = wb::planMaterialDeduction(slots6, 2, matchAll, need34);
    CHECK_FALSE(failPlan.ok);
    CHECK(failPlan.steps.empty());

    // 2) Player has 7 iron across two slots (4 + 3) -> succeeds and deducts 4 from slot 0 and 3 from slot 1!
    std::vector<wb::InventorySlotSummary> slots7{{0, 4}, {1, 3}};
    auto okPlan = wb::planMaterialDeduction(slots7, 2, matchAll, need34);
    REQUIRE(okPlan.ok);
    REQUIRE(okPlan.steps.size() == 2);
    CHECK(okPlan.steps[0] == wb::DeductionStep{0, 4});
    CHECK(okPlan.steps[1] == wb::DeductionStep{1, 3});

    // 3) Asymmetric overlap: mat 0 accepts {iron|gold} (need 1), mat 1 accepts {iron} (need 1).
    //    Slot 0 has 1 iron, slot 1 has 1 gold -> MRV fallback reserves iron for mat 1 and gold for mat 0!
    std::vector<wb::InventorySlotSummary> asymSlots{{0, 1}, {1, 1}};
    auto asymMatch = [](size_t m, size_t s) { return m == 0 ? (s == 0 || s == 1) : (s == 0); };
    auto need1     = [](size_t) { return 1; };
    auto asymPlan  = wb::planMaterialDeduction(asymSlots, 2, asymMatch, need1);
    REQUIRE(asymPlan.ok);
    REQUIRE(asymPlan.steps.size() == 2);
    CHECK(asymPlan.steps[0] == wb::DeductionStep{0, 1});
    CHECK(asymPlan.steps[1] == wb::DeductionStep{1, 1});
}

TEST_CASE("Workbench: 2-block-wide cardinal orientation and wire packet round-trip") {
    CHECK(wb::cardinalFromYaw(0.f) == "north");
    CHECK(wb::cardinalFromYaw(90.f) == "east");
    CHECK(wb::cardinalFromYaw(180.f) == "south");
    CHECK(wb::cardinalFromYaw(-90.f) == "west");

    CHECK(wb::footToHeadOffset("north") == wb::GridOffset{-1, 0});
    CHECK(wb::footToHeadOffset("east") == wb::GridOffset{0, -1});
    CHECK(wb::footToHeadOffset("south") == wb::GridOffset{1, 0});
    CHECK(wb::footToHeadOffset("west") == wb::GridOffset{0, 1});

    wb::wire::OpenMsg openMsg{"tacz:gun_smith_table", 12, 64, -34, 7};
    CHECK(wb::wire::decodeOpen(wb::wire::encodeOpen(openMsg)) == openMsg);

    wb::wire::CraftRequestMsg reqMsg{"tacz:gun/ak47", 42};
    CHECK(wb::wire::decodeCraftRequest(wb::wire::encodeCraftRequest(reqMsg)) == reqMsg);

    wb::wire::CraftResultMsg resMsg{42, true, "ok"};
    CHECK(wb::wire::decodeCraftResult(wb::wire::encodeCraftResult(resMsg)) == resMsg);
}

TEST_CASE("Workbench: recipe sorting prioritizes tacz namespace, then other namespaces, sort asc, recipeId") {
    wb::RecipeSortKey tacz10{true, "tacz", 10, "tacz:gun/b"};
    wb::RecipeSortKey tacz20{true, "tacz", 20, "tacz:gun/a"};
    wb::RecipeSortKey alpha1{true, "alpha", 1, "alpha:gun/a"};
    wb::RecipeSortKey zeta1{true, "zeta", 1, "zeta:gun/a"};
    wb::RecipeSortKey tacz10a{true, "tacz", 10, "tacz:gun/a"};
    wb::RecipeSortKey invalid{false, {}, 0, "z:custom"};

    CHECK(wb::recipeSortLess(tacz10a, tacz10));
    CHECK(wb::recipeSortLess(tacz10, tacz20));
    CHECK(wb::recipeSortLess(tacz20, alpha1)); // tacz always before other namespaces
    CHECK(wb::recipeSortLess(alpha1, zeta1));
    CHECK(wb::recipeSortLess(zeta1, invalid)); // nullsLast
}

#ifdef TACZ_PROJECT_DIR
TEST_CASE("Workbench: TACZ-1.2.0 default pack loads 199 recipes, filters, blocks, pack_info, By Item In Hand, and crafted gun NBT") {
    auto const& packs = defaultPack120();

    // 1. Exact counts from TACZ-1.2.0 default pack
    CHECK(packs.recipes().size() == 199);
    CHECK(packs.recipeFilters().size() == 1);
    CHECK(packs.blocks().size() == 3);

    auto const* info = packs.packInfo("tacz");
    REQUIRE(info != nullptr);
    CHECK(info->name == "pack.tacz.tacz_default_gun.name");
    CHECK(info->version == "1.1.8");
    CHECK_FALSE(info->desc.empty());
    CHECK_FALSE(info->license.empty());
    CHECK_FALSE(info->authors.empty());
    CHECK_FALSE(info->date.empty());
    CHECK_FALSE(info->url.empty());

    auto const* defaultFilter = packs.recipeFilter({"tacz", "default"});
    REQUIRE(defaultFilter != nullptr);
    CHECK(defaultFilter->contains(*pack::ResourceId::parse("tacz:gun/ak47")));
    CHECK_FALSE(defaultFilter->contains(*pack::ResourceId::parse("tacz:test")));

    auto const* tableBlock = packs.block({"tacz", "gun_smith_table"});
    REQUIRE(tableBlock != nullptr);
    CHECK(tableBlock->data.filter == pack::ResourceId{"tacz", "default"});
    CHECK(tableBlock->data.tabs.size() == 9);

    // 2. MVP default (tableFilterEnabled=false): all 199 recipes appear on tacz:gun_smith_table
    //    across the 16 default tabs (non-empty tabs only: 15 tabs since misc has 0 recipes).
    wb::WorkbenchFilterOptions mvpOpts;
    mvpOpts.tableFilterEnabled = false;
    auto mvpTabs = wb::classifyWorkbenchRecipes(packs, {"tacz", "gun_smith_table"}, mvpOpts);
    size_t totalMvpRecipes = 0;
    bool hasAmmoTab = false, hasRifleTab = false, hasScopeTab = false;
    for (auto const& t : mvpTabs) {
        totalMvpRecipes += t.recipes.size();
        if (t.tab.id == pack::ResourceId{"tacz", "ammo"}) {
            hasAmmoTab = true;
            CHECK(t.recipes.size() == 25);
        }
        if (t.tab.id == pack::ResourceId{"tacz", "rifle"}) hasRifleTab = true;
        if (t.tab.id == pack::ResourceId{"tacz", "scope"}) hasScopeTab = true;
    }
    CHECK(totalMvpRecipes == 199);
    CHECK(hasAmmoTab);
    CHECK(hasRifleTab);
    CHECK(hasScopeTab);

    // Strict table filter mode on ammo_workbench only shows ammo sub-tabs (25 recipes)
    wb::WorkbenchFilterOptions strictOpts;
    strictOpts.tableFilterEnabled = true;
    auto ammoWbTabs = wb::classifyWorkbenchRecipes(packs, {"tacz", "ammo_workbench"}, strictOpts);
    size_t ammoWbTotal = 0;
    for (auto const& t : ammoWbTabs) ammoWbTotal += t.recipes.size();
    CHECK(ammoWbTotal == 25);

    // 3. By Item In Hand filtering
    // 3a) Holding AK47 -> shows 7.62x39 ammo and AK47-compatible attachments, NO guns
    wb::WorkbenchFilterOptions handGunOpts;
    handGunOpts.byHand   = true;
    handGunOpts.heldItem = pack::ItemIdentity{pack::ItemKind::Gun, {"tacz", "ak47"}};
    auto handGunTabs = wb::classifyWorkbenchRecipes(packs, {"tacz", "gun_smith_table"}, handGunOpts);
    bool found762 = false, foundAnyAttachment = false, foundAnyGun = false;
    for (auto const& t : handGunTabs) {
        for (auto const* r : t.recipes) {
            if (r->result.kind == pack::RecipeResultKind::Gun) foundAnyGun = true;
            if (r->result.kind == pack::RecipeResultKind::Ammo && r->result.id == pack::ResourceId{"tacz", "762x39"}) found762 = true;
            if (r->result.kind == pack::RecipeResultKind::Attachment) foundAnyAttachment = true;
        }
    }
    CHECK(found762);
    CHECK(foundAnyAttachment);
    CHECK_FALSE(foundAnyGun);

    // 3b) Holding 7.62x39 ammo -> shows only guns using 7.62x39 (including ak47)
    wb::WorkbenchFilterOptions handAmmoOpts;
    handAmmoOpts.byHand   = true;
    handAmmoOpts.heldItem = pack::ItemIdentity{pack::ItemKind::Ammo, {"tacz", "762x39"}};
    auto handAmmoTabs = wb::classifyWorkbenchRecipes(packs, {"tacz", "gun_smith_table"}, handAmmoOpts);
    bool foundAk47 = false, foundNonGun = false;
    for (auto const& t : handAmmoTabs) {
        for (auto const* r : t.recipes) {
            if (r->result.kind != pack::RecipeResultKind::Gun) foundNonGun = true;
            if (r->result.id == pack::ResourceId{"tacz", "ak47"}) foundAk47 = true;
        }
    }
    CHECK(foundAk47);
    CHECK_FALSE(foundNonGun);

    // 3c) Holding scope_acog_ta31 attachment -> shows only guns that allow it
    wb::WorkbenchFilterOptions handAttOpts;
    handAttOpts.byHand   = true;
    handAttOpts.heldItem = pack::ItemIdentity{pack::ItemKind::Attachment, {"tacz", "scope_acog_ta31"}};
    auto handAttTabs = wb::classifyWorkbenchRecipes(packs, {"tacz", "gun_smith_table"}, handAttOpts);
    size_t compatGuns = 0;
    for (auto const& t : handAttTabs) {
        for (auto const* r : t.recipes) {
            CHECK(r->result.kind == pack::RecipeResultKind::Gun);
            ++compatGuns;
        }
    }
    CHECK(compatGuns > 0);

    // 4. Crafted gun NBT: ammo_count=0, HasBulletInBarrel=false, pre-installed attachments (ai_awp scope!)
    auto const* awpRecipe = packs.recipe({"tacz", "gun/ai_awp"});
    REQUIRE(awpRecipe != nullptr);
    auto const* awpGun = packs.gun({"tacz", "ai_awp"});
    REQUIRE(awpGun != nullptr);
    CHECK(awpRecipe->result.ammoCount == 0);
    REQUIRE(awpRecipe->result.attachments.contains("SCOPE"));
    CHECK(awpRecipe->result.attachments.at("SCOPE") == pack::ResourceId{"tacz", "scope_contender"});

    auto craftedTag = wb::craftedGunUserData({"tacz", "ai_awp"}, awpGun->data, awpRecipe->result, packs);
    CHECK(craftedTag.at("GunId") == "tacz:ai_awp");
    CHECK(craftedTag.at("GunCurrentAmmoCount") == 0);
    CHECK(craftedTag.at("HasBulletInBarrel") == false);
    REQUIRE(craftedTag.contains("AttachmentSCOPE"));
    CHECK(craftedTag.at("AttachmentSCOPE").at("tag").at("AttachmentId") == "tacz:scope_contender");
    CHECK(craftedTag.at("AttachmentSCOPE").at("Count") == 1);
    CHECK(craftedTag.at("AttachmentSCOPE").at("id") == "tacz:attachment");

    // 5. Verify BP block & crafting recipe JSONs exist and are valid JSON
    auto root = std::filesystem::path(TACZ_PROJECT_DIR);
    {
        std::ifstream f(root / "packs/behavior_packs/tacz_bp/blocks/gun_smith_table.json");
        REQUIRE(f.good());
        auto j = nlohmann::json::parse(f);
        auto const& desc = j.at("minecraft:block").at("description");
        CHECK(desc.at("identifier") == "tacz:gun_smith_table");
        CHECK(desc.at("states").at("tacz:part") == nlohmann::json::array({0, 1}));
    }
    {
        std::ifstream f(root / "packs/behavior_packs/tacz_bp/recipes/gun_smith_table.json");
        REQUIRE(f.good());
        auto j = nlohmann::json::parse(f);
        auto const& r = j.at("minecraft:recipe_shaped");
        CHECK(r.at("result").at("item") == "tacz:gun_smith_table");
        CHECK(r.at("key").at("L").at("tag") == "minecraft:logs");
    }
}
#endif
