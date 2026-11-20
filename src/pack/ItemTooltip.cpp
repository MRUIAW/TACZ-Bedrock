#include "pack/ItemTooltip.h"
#include "pack/AttachmentCompatibility.h"
#include "gun/AttachmentEffects.h"
#include "gun/LaserColor.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <sstream>
namespace tacz::pack {
namespace {
std::string decimal(double n,int digits) {
    if (!std::isfinite(n)) n=0;
    std::ostringstream out; out.imbue(std::locale::classic());
    out<<std::fixed<<std::setprecision(digits)<<n;
    auto s=out.str();
    if (s.find('.')!=std::string::npos) { while (s.ends_with('0')) s.pop_back(); if (s.ends_with('.')) s.pop_back(); }
    if (s=="-0") s="0";
    return s;
}
std::string percent(double n,int digits=2) { return decimal(n*100,digits)+"%"; }
std::string argument(std::string s,std::string const& arg) {
    auto at=s.find("%s"); if (at!=std::string::npos) s.replace(at,2,arg); return s;
}
using Json=nlohmann::json;
Json field(Json const& data,char const* key) {
    return data.is_object() ? data.value(key,Json{}) : Json{};
}
double number(Json const& data,char const* key,double fallback=0) {
    auto value=field(data,key);
    return value.is_number() && std::isfinite(value.get<double>()) ? value.get<double>() : fallback;
}
// A tooltip probe against Java's fixed sample value (IJsonProperty.initComponents): the same
// AttachmentPropertyManager.eval a gun uses, including the modifier's Lua function.
int modifierDirection(Json const& value,double sample,bool rounded=false) {
    if (!value.is_object()) return 0;
    auto result=gun::evaluateModifiers(sample,{gun::staticModifier(&value)});
    if (!std::isfinite(result)) return 0;
    if (rounded) result=std::floor(result+.5); // Java Math.round
    return result>sample ? 1 : result<sample ? -1 : 0;
}
std::string rgbHex(int color) {
    char text[8]; std::snprintf(text,sizeof text,"#%06X",static_cast<unsigned>(color)&0xFFFFFFu);
    return text;
}
std::string attachmentPackFooter(std::string_view name) {
    constexpr std::string_view base="§9§o";
    constexpr std::string_view prefix="§";
    std::string footer(base);
    while (!name.empty()) {
        if (!name.starts_with(prefix) || name.size()==prefix.size()) {
            footer+=name.front();
            name.remove_prefix(1);
            continue;
        }
        char code=name[prefix.size()];
        if (code>='A' && code<='Z') code+='a'-'A';
        // Java underline and strikethrough are different colours in Bedrock.
        if (code=='r') {
            footer+="§r";
            footer+=base;
        } else if (code!='m' && code!='n') {
            // Java colours clear preceding decorations, including the footer's base italic.
            if (std::string_view("0123456789abcdef").find(code)!=std::string_view::npos) footer+="§r";
            footer+=prefix;
            footer+=code;
        }
        name.remove_prefix(prefix.size()+1);
    }
    return footer;
}
// A tooltip line can only carry the 16 legacy formatting colours, so the 24-bit laser colour is
// approximated by the nearest one (squared RGB distance). Black and dark blue are skipped: they
// are unreadable on the dark tooltip box.
std::string nearestLegacyColor(int color) {
    struct Legacy { char code; int rgb; };
    constexpr Legacy palette[]={{'2',0x00AA00},{'3',0x00AAAA},{'4',0xAA0000},{'5',0xAA00AA},{'6',0xFFAA00},
        {'7',0xAAAAAA},{'8',0x555555},{'9',0x5555FF},{'a',0x55FF55},{'b',0x55FFFF},{'c',0xFF5555},{'d',0xFF55FF},{'e',0xFFFF55},{'f',0xFFFFFF}};
    auto channel=[](int rgb,int shift) { return (rgb>>shift)&0xFF; };
    char best='f'; long bestDistance=-1;
    for (auto const& candidate:palette) {
        long distance=0;
        for (int shift:{16,8,0}) { long d=channel(color,shift)-channel(candidate.rgb,shift); distance+=d*d; }
        if (bestDistance<0 || distance<bestDistance) { best=candidate.code; bestDistance=distance; }
    }
    return std::string("§")+best;
}
void attachmentDetails(std::vector<std::string>& lines,AttachmentEntry const& entry,AttachmentDisplay const* display,
                       GunPackRegistry const& packs,std::string const& locale,std::optional<int> laserColor) {
    auto line=[&](std::string const& color,std::string const& key) { lines.push_back(color+packs.localize(key,locale)+"§r"); };
    auto const& data=entry.data;
    auto const& raw=data.modifier;
    auto signedLine=[&](std::string const& key,int direction,bool positivelyBetter) {
        if (direction) line((direction>0)==positivelyBetter ? "§a" : "§c",
            "tooltip.tacz.attachment."+key+(direction>0 ? ".increase" : ".decrease"));
    };
    auto probe=[&](char const* key,double sample,bool better,bool rounded=false) {
        signedLine(key,modifierDirection(field(raw,key),sample,rounded),better);
    };
    if (field(raw,"recoil_push").is_object()) line("§b","tooltip.tacz.attachment.recoil_push");
    if (data.flashHider && std::isfinite(*data.flashHider) && *data.flashHider>=0)
        signedLine("flash_hider",*data.flashHider>1 ? 1 : *data.flashHider<1 ? -1 : 0,false);
    if (data.smokeHider && std::isfinite(*data.smokeHider) && *data.smokeHider>=0)
        signedLine("smoke_hider",*data.smokeHider>1 ? 1 : *data.smokeHider<1 ? -1 : 0,false);
    // Java: a stored colour wins, else the display's laser config default; no laser config and no stored colour = no line.
    auto laserConfig=display ? gun::laser::configOf(display->raw) : std::nullopt;
    if (laserColor || laserConfig) {
        int rgb=gun::laser::rgb(laserColor ? *laserColor : laserConfig->defaultColor);
        lines.push_back(nearestLegacyColor(rgb)+argument(packs.localize("tooltip.tacz.attachment.laser.color",locale),rgbHex(rgb))+"§r");
    }
    if (entry.index.type=="scope" && display && display->zoom) {
        std::string zoom;
        for (float value:*display->zoom) {
            if (!zoom.empty()) zoom+=", ";
            auto text=decimal(value,6);
            if (text.find('.')==std::string::npos) text+=".0"; // Float.toString, e.g. x2.0
            zoom+="x"+text;
        }
        lines.push_back("§6"+argument(packs.localize("tooltip.tacz.attachment.zoom",locale),zoom)+"§r");
    }
    if (entry.index.type=="extended_mag" && data.extendedMagLevel>=1 && data.extendedMagLevel<=3)
        line(data.extendedMagLevel==1 ? "§7" : data.extendedMagLevel==2 ? "§9" : "§d",
             "tooltip.tacz.attachment.extended_mag_level_"+std::to_string(data.extendedMagLevel));
    // AttachmentPropertyManager registration order, including deprecated fields.
    auto ads=field(raw,"ads");
    if (ads.is_null()) ads=Json{{"addend",number(raw,"ads_addend")}};
    signedLine("ads",modifierDirection(ads,.2),false);
    probe("ammo_speed",300,true); probe("armor_ignore",.5,true); probe("damage",9,true);
    probe("effective_range",25,true);
    if (field(field(raw,"explosion"),"explode")==true) line("§6","tooltip.tacz.attachment.explosion");
    probe("head_shot",2,true);
    for (auto key:{"entity","block"}) if (field(field(raw,"ignite"),key)==true)
        line("§a",std::string("tooltip.tacz.attachment.ignite.")+key);
    auto inaccuracy=field(raw,"inaccuracy");
    if (inaccuracy.is_null()) inaccuracy=Json{{"addend",number(raw,"inaccuracy_addend")}};
    // Dispersion increase means accuracy decrease: Java deliberately reverses
    // the translation suffix as well as the green/red direction here.
    signedLine("inaccuracy",-modifierDirection(inaccuracy,5),true);
    for (auto key:{"aim_inaccuracy","sneak_inaccuracy","lie_inaccuracy"})
        signedLine(key,-modifierDirection(field(raw,key),5),true);
    probe("knockback",.2,true); probe("pierce",5,true,true);
    for (auto key:{"pitch","yaw"}) {
        auto recoil=field(raw,"recoil");
        auto value=field(recoil,key);
        if (recoil.is_null()) value=Json{{"percent",number(field(raw,"recoil_modifier"),key)}};
        signedLine(key,modifierDirection(value,1),false);
    }
    probe("rpm",300,true,true);
    auto silence=field(raw,"silence"),distance=field(silence,"distance");
    if (distance.is_null()) distance=Json{{"addend",number(silence,"distance_addend")}};
    auto soundDirection=modifierDirection(distance,64,true); // Java default configuration (GunConfig:21)
    // Java 1.2.0 uses .increase in both branches (SilenceModifier:80-82).
    if (soundDirection) line(soundDirection>0 ? "§c" : "§a","tooltip.tacz.attachment.sound_distance.increase");
    if (field(silence,"use_silence_sound")==true) line("§a","tooltip.tacz.attachment.silence");
    auto weight=field(raw,"weight_modifier");
    if (weight.is_null()) weight=Json{{"addend",number(raw,"weight")}};
    signedLine("weight",modifierDirection(weight,.2),false);
    auto movement=field(raw,"movement_speed");
    for (auto const& [fieldName,key]:std::vector<std::pair<char const*,char const*>>{
        {"base","movement_speed"},{"aim","aim_speed"},{"reload","reload_speed"}}) {
        auto amount=number(movement,fieldName); signedLine(key,amount>0 ? 1 : amount<0 ? -1 : 0,true);
    }
}

template<class Visitor>
void forEachSupportedGun(GunPackRegistry const& packs,AttachmentEntry const& entry,Visitor&& visit) {
    auto const tags=attachmentRuleTags(packs);
    auto const attachmentId=entry.id.toString();
    std::string_view type=entry.index.type;
    for (auto const& names:gun::AttachmentTypes) if (names.serialized==type) { type=names.constant; break; }
    for (auto const& [id,gun]:packs.guns()) {
        if (gun::allowAttachment(id.toString(),attachmentId,type,tags,&gun.data.allowAttachmentTypes)) visit(id);
    }
}

AttachmentRichTooltip attachmentText(GunPackRegistry const& packs,ResourceId const& id,AttachmentEntry const* entry,
    std::string const& locale,TooltipState const& state,std::string const& customName) {
    AttachmentRichTooltip out;
    auto title=customName.empty() ? itemName(packs,{ItemKind::Attachment,id},locale) : stripFormatting(customName);
    if (customName.empty() && entry && !entry->index.name.empty()) title=packs.localize(entry->index.name,locale);
    out.upperLines.push_back("§r§f"+title+"§r");
    if (!entry) return out;

    if (!entry->index.tooltip.empty()) {
        std::istringstream text(packs.localize(entry->index.tooltip,locale));
        std::string part;
        while (std::getline(text,part)) out.upperLines.push_back("§7"+part+"§r");
    }
    auto display=entry->index.display ? packs.attachmentDisplay(*entry->index.display) : nullptr;
    attachmentDetails(out.upperLines,*entry,display,packs,locale,state.laserColor);
    out.shiftHint="§7"+packs.localize("tooltip.tacz.attachment.yaw.shift",locale)+"§r";
    out.supportBanner=packs.localize("tooltip.tacz.attachment.yaw.support",locale);
    auto packName=packs.packDisplayName(id,locale);
    if (!packName.empty()) out.lowerLines.push_back(attachmentPackFooter(packName)+"§r");
    return out;
}
}
std::string ItemTooltip::text() const {
    std::string out;
    for (auto const& line:lines) { if (!out.empty()) out+='\n'; out+=line; }
    return out;
}
std::vector<std::string> AttachmentRichTooltip::textLines(bool shift) const {
    auto lines=upperLines;
    if (shift && supportBanner) lines.push_back("§7"+*supportBanner+"§r");
    if (!shift && !shiftHint.empty()) lines.push_back(shiftHint);
    lines.insert(lines.end(),lowerLines.begin(),lowerLines.end());
    return lines;
}
AttachmentRichTooltip buildAttachmentTooltip(GunPackRegistry const& packs,ResourceId const& id,std::string const& locale,
    TooltipState const& state,std::string const& customName,std::span<std::string const> lore) {
    auto entry=packs.attachment(id);
    auto out=attachmentText(packs,id,entry,locale,state,customName);
    if (entry) forEachSupportedGun(packs,*entry,[&](ResourceId const& gun) {
        out.supportedGuns.push_back({gun,itemIcon(packs,{ItemKind::Gun,gun})});
    });
    for (auto const& line:lore) out.lowerLines.push_back("§r§7"+line+"§r");
    // Match the native hover's line splitting so multiline pack text or lore
    // contributes its full height to the sections around the icon grid.
    out.upperLines=tooltipLines(ItemTooltip{std::move(out.upperLines),std::nullopt}.text());
    out.lowerLines=tooltipLines(ItemTooltip{std::move(out.lowerLines),std::nullopt}.text());
    return out;
}
std::vector<std::string> tooltipLines(std::string_view text) {
    std::vector<std::string> lines;
    while (!text.empty()) {
        auto end=text.find('\n');
        lines.emplace_back(text.substr(0,end));
        if (end==std::string_view::npos) break;
        text.remove_prefix(end+1);
    }
    return lines;
}
std::string tooltipIdentityMarker(std::string_view id) {
    // Formatting codes only. Identical visible names/modifiers must not bind
    // different attachment allow lists to the same cached native hover content.
    constexpr char hex[]="0123456789abcdef";
    std::string out="§r";
    for (unsigned char c:id) { out+="§"; out+=hex[c>>4]; out+="§"; out+=hex[c&15]; }
    return out+"§r";
}
std::optional<int> tooltipAmmoIconLine(std::string_view drawn,std::string_view built) {
    auto marker=built.find(AmmoIconMarker);
    if (marker==std::string_view::npos) return std::nullopt;
    auto at=drawn.find(built.substr(marker));
    if (at==std::string_view::npos) return std::nullopt;
    return static_cast<int>(std::count(drawn.begin(),drawn.begin()+at,'\n'));
}
ItemTooltip buildItemTooltip(GunPackRegistry const& packs,ItemIdentity const& identity,std::string const& locale,
    TooltipState const& state,std::string const& customName) {
    ItemTooltip out;
    auto tr=[&](std::string const& key) { return packs.localize(key,locale); };
    auto line=[&](std::string s) { out.lines.push_back(std::move(s)+"§r"); };
    if (identity.kind==ItemKind::Attachment) {
        auto entry=packs.attachment(identity.id);
        auto attachment=attachmentText(packs,identity.id,entry,locale,state,customName);
        if (!entry || !state.attachmentShift) {
            out.lines=attachment.textLines(false);
            return out;
        }
        out.lines=std::move(attachment.upperLines);
        line("§7"+*attachment.supportBanner);
        size_t count=0;
        forEachSupportedGun(packs,*entry,[&](ResourceId const& id) {
            if (count++<AttachmentGunNameLimit) line("§7"+itemName(packs,{ItemKind::Gun,id},locale));
        });
        if (count>AttachmentGunNameLimit)
            line("§7"+argument(tr("tooltip.tacz.attachment.more_guns"),std::to_string(count-AttachmentGunNameLimit)));
        out.lines.insert(out.lines.end(),attachment.lowerLines.begin(),attachment.lowerLines.end());
        return out;
    }
    auto title=customName.empty() ? itemName(packs,identity,locale) : stripFormatting(customName);
    // Java AmmoItem.getName returns the translated component, including the
    // pack's formatting. Keep custom names/gun titles on the existing path.
    if (customName.empty() && identity.kind==ItemKind::Ammo)
        if (auto ammo=packs.ammo(identity.id)) title=tr(ammo->index.name);
    line("§r§f"+title);
    auto packName=packs.packDisplayName(identity.id,locale);
    if (identity.kind==ItemKind::Ammo) {
        if (auto ammo=packs.ammo(identity.id); ammo && !ammo->index.tooltip.empty()) line("§7"+tr(ammo->index.tooltip));
        line("§9"+tr("itemGroup.tab.tacz.ammo"));
        if (!packName.empty()) line("§9§o"+packName);
        return out;
    }
    auto gun=identity.kind==ItemKind::Gun ? packs.gun(identity.id) : nullptr;
    if (!gun) return out;
    auto const& data=gun->data;
    auto display=gun->index.display ? packs.gunDisplay(*gun->index.display) : nullptr;
    auto shown=[&](unsigned bit) { return !(state.hideFlags&(1u<<bit)); };
    auto type=tr("tacz.type."+gun->index.type+".name");
    if (shown(0) && !gun->index.tooltip.empty()) line("§7"+tr(gun->index.tooltip));
    if (shown(1) && data.ammoId) {
        ItemIdentity ammo{ItemKind::Ammo,*data.ammoId};
        out.ammoIcon=itemIcon(packs,ammo);
        auto indent=out.ammoIcon ? std::string(AmmoIconMarker)+"     " : std::string{};
        // The title is forced white, but inside the Java gun panel the pack's
        // ammo-name formatting is retained on top of its orange base colour.
        auto entry=packs.ammo(*data.ammoId);
        line(indent+"§6"+(entry ? tr(entry->index.name) : itemName(packs,ammo,locale)));
        int chamber=state.chamber && data.bolt!=Bolt::OpenBolt ? 1 : 0;
        int current=std::max(0,state.ammo)+chamber,max=std::max(0,state.capacity.value_or(data.ammoAmount))+chamber;
        auto count=display && display->ammoPercent ? percent(double(current)/std::max(1,max),0)
            : std::to_string(current)+"/"+std::to_string(max);
        if (state.dummy) count+=" ("+std::to_string(std::max(0,*state.dummy))+")";
        line(std::string(out.ammoIcon ? "     " : "")+(data.reload.type==FeedType::Inventory ? "§e"+tr("tooltip.tacz.gun.inventory_mode") : "§8"+count));
    }
    auto adjust=data.fireModeAdjustFor(state.mode);
    auto const& extra=data.bullet.extraDamage;
    double damage=extra && !extra->damageAdjust.empty() ? extra->damageAdjust.front().damage : data.bullet.damage;
    if (adjust) damage+=adjust->damage;
    if (shown(2)) {
        line("§8"+tr("tooltip.tacz.gun.level")+"§5"+"0 (MAX)"); // ModernKineticGunItem: level=maxLevel=0
        line("§8"+tr("tooltip.tacz.gun.type")+"§b"+type);
        auto damageText=decimal(damage,2);
        auto style=display ? display->raw.find("damage_style") : nlohmann::json::const_iterator{};
        if (display && style!=display->raw.end() && style->is_string() && *style=="per_projectile" && data.bullet.bulletAmount>1)
            damageText=decimal(damage/data.bullet.bulletAmount,2)+"x"+std::to_string(data.bullet.bulletAmount);
        if (data.bullet.explosion && data.bullet.explosion->explode)
            damageText+=" + "+decimal(data.bullet.explosion->damage,2)+tr("tooltip.tacz.gun.explosion");
        line("§8"+tr("tooltip.tacz.gun.damage")+"§b"+damageText);
    }
    if (shown(3)) {
        double armor=extra ? std::clamp(double(extra->armorIgnore)+(adjust ? adjust->armorIgnore : 0),0.,1.) : 0;
        double head=extra ? double(extra->headShotMultiplier)+(adjust ? adjust->headShotMultiplier : 0) : 1;
        line("§6"+argument(tr("tooltip.tacz.gun.armor_ignore"),percent(armor)));
        line("§6"+argument(tr("tooltip.tacz.gun.head_shot_multiplier"),percent(head)));
        line("§c"+argument(tr("tooltip.tacz.gun.movement_speed"),percent(-.015*data.weight,1)));
    }
    if (shown(4)) line("§e§o"+argument(tr("tooltip.tacz.gun.tips"),"Z")); // display compatibility only; refit is not implemented
    if (shown(5) && !packName.empty()) line("§9§o"+packName);
    line("§9"+type); // creative/type footer as in the Java inventory tooltip
    return out;
}
}
