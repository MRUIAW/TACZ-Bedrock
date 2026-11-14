#include <doctest/doctest.h>
#include "pack/ItemTooltip.h"
#include "pack/AttachmentCompatibility.h"
using namespace tacz;
namespace {
auto tooltipPacks() {
    pack::GunPackRegistry packs;
    std::vector<std::unique_ptr<pack::PackSource>> sources;
    sources.push_back(pack::openFolderPack(std::filesystem::path(TACZ_PROJECT_DIR)/
        "_reference/TACZ-1.2.0/src/main/resources/assets/tacz/custom/tacz_default_gun"));
    packs.load(std::move(sources),[](auto const&){},[](auto const&){}); return packs;
}
pack::ItemIdentity scope{pack::ItemKind::Attachment,{"tacz","scope_acog_ta31"}};
}
TEST_CASE("Java TA31 attachment tooltip has zoom ads weight shift and pack footer without type line") {
    auto packs=tooltipPacks();
    auto text=pack::buildItemTooltip(packs,scope,"zh_CN");
    REQUIRE(text.lines.size()==6);
    CHECK(text.lines[0].find("§a")!=std::string::npos);
    CHECK(text.lines[1]=="§6放大倍率：x2.5§r");
    CHECK(text.lines[2]=="§c+ 开镜时间§r"); CHECK(text.lines[3]=="§c+ 重量§r");
    CHECK(text.lines[4]=="§7按下 [Shift] 键查看支持枪械§r");
    CHECK(text.lines[5].starts_with("§9§o"));
    CHECK(pack::buildItemTooltip(packs,scope,"en_us").lines[2]=="§c+ ADS Time§r");
}
TEST_CASE("Attachment tooltip modifier table covers defaults signs colors legacy and skipped scripts") {
    auto packs=tooltipPacks(); auto entry=const_cast<pack::AttachmentEntry*>(packs.attachment(scope.id)); REQUIRE(entry);
    struct Row { nlohmann::json raw; std::string expected; bool shown=true; };
    for (auto const& row:std::vector<Row>{
        {{{"ads",{{"addend",.1}}}},"§c+ 开镜时间"},
        {{{"ads",{{"addend",-.1}}}},"§a- 开镜时间"},
        {{{"ads",{{"percent",-.5}}}},"§a- 开镜时间"},
        {{{"ads",{{"multiplier",2}}}},"§c+ 开镜时间"},
        {{{"ads",{{"addend",0},{"percent",0},{"multiplier",1}}}},"开镜时间",false},
        {{{"ads",{{"addend",.1},{"function","return 0"}}}},"开镜时间",false},
        {{{"ads_addend",.1}},"§c+ 开镜时间"},
        {{{"weight",-1}},"§a- 重量"},
        {{{"weight_modifier",{{"multiplier",2}}}},"§c+ 重量"},
        {{{"damage",{{"percent",.1}}}},"§a+ 伤害"},
        {{{"damage",{{"multiplier",.5}}}},"§c- 伤害"},
        {{{"inaccuracy",{{"addend",1}}}},"§c- 腰际射击精度"},
        {{{"aim_inaccuracy",{{"percent",-.1}}}},"§a+ 瞄准精度"},
        {{{"recoil_modifier",{{"pitch",-.1}}}},"§a- 竖直后座力"},
        {{{"rpm",{{"addend",.1}}}},"射速",false},
        {{{"custom:unknown",{{"addend",99}}}},"伤害",false},
        {nlohmann::json::object(),"开镜时间",false}}) {
        CAPTURE(row.raw); entry->data.modifier=row.raw;
        CHECK((pack::buildItemTooltip(packs,scope,"zh_cn").text().find(row.expected)!=std::string::npos)==row.shown);
    }
}
TEST_CASE("Attachment tooltip zoom is optional display-only and Shift list uses shared allow rules") {
    auto packs=tooltipPacks(); auto entry=const_cast<pack::AttachmentEntry*>(packs.attachment(scope.id)); REQUIRE(entry);
    auto display=const_cast<pack::AttachmentDisplay*>(packs.attachmentDisplay(*entry->index.display)); REQUIRE(display);
    for (auto zoom:{std::optional<std::vector<float>>{},std::optional(std::vector<float>{1,2.5f,4})}) {
        display->zoom=zoom;
        auto text=pack::buildItemTooltip(packs,scope,"zh_cn").text();
        CHECK((text.find("放大倍率")!=std::string::npos)==zoom.has_value());
        if (zoom) CHECK(text.find("x1.0, x2.5, x4.0")!=std::string::npos);
    }
    entry->index.display=pack::ResourceId{"missing","display"};
    auto text=pack::buildItemTooltip(packs,scope,"zh_cn").text(); CHECK(text.find("放大倍率")==std::string::npos);
    CHECK(text.find("+ 开镜时间")!=std::string::npos); CHECK(text.find("§9§o")!=std::string::npos);
    pack::TooltipState state; state.attachmentShift=true;
    auto shifted=pack::buildItemTooltip(packs,scope,"zh_cn",state);
    CHECK(shifted.text().find("按下 [Shift]")==std::string::npos);
    CHECK(shifted.text().find("支持枪械：")!=std::string::npos);
    auto tags=pack::attachmentRuleTags(packs); size_t expected=0;
    for (auto const& [id,gun]:packs.guns()) if (gun::allowAttachment(id.toString(),scope.id.toString(),"SCOPE",tags,&gun.data.allowAttachmentTypes)) {
        ++expected; CHECK(shifted.text().find(pack::itemName(packs,{pack::ItemKind::Gun,id},"zh_cn"))!=std::string::npos);
    }
    CHECK(expected>0); CHECK(shifted.lines.size()==expected+5); // missing display removed zoom above
}
TEST_CASE("Attachment muzzle summaries ignore negative nonfinite and identity factors like Java") {
    auto packs=tooltipPacks(); auto entry=const_cast<pack::AttachmentEntry*>(packs.attachment(scope.id)); REQUIRE(entry);
    struct Row { std::optional<float> value; std::string color,suffix; };
    for (auto const& row:std::vector<Row>{
        {std::nullopt,"",""},{-1,"",""},{std::numeric_limits<float>::infinity(),"",""},
        {std::numeric_limits<float>::quiet_NaN(),"",""},{1,"",""},
        {0,"§a","decrease"},{.5f,"§a","decrease"},{2,"§c","increase"}}) {
        entry->data.flashHider=row.value; entry->data.smokeHider=row.value;
        auto tooltip=pack::buildItemTooltip(packs,scope,"en_us");
        for (auto key:{"flash_hider","smoke_hider"}) {
            auto prefix=std::string("tooltip.tacz.attachment.")+key;
            auto decrease=packs.localize(prefix+".decrease","en_us");
            auto increase=packs.localize(prefix+".increase","en_us");
            if (row.suffix.empty()) {
                CHECK(tooltip.text().find(decrease)==std::string::npos);
                CHECK(tooltip.text().find(increase)==std::string::npos);
            } else CHECK(tooltip.text().find(row.color+packs.localize(prefix+"."+row.suffix,"en_us"))!=std::string::npos);
        }
    }
}
