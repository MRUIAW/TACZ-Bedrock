#include "pack/ItemTooltip.h"
#include "gun/AllowAttachment.h"
#include "gun/AttachmentEffects.h"
#include "gun/LaserColor.h"
#include <algorithm>
#include <array>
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
Json const* field(Json const* data,char const* key) {
    if (!data || !data->is_object()) return nullptr;
    auto it=data->find(key);
    return it==data->end() ? nullptr : &*it;
}
Json const* field(Json const& data,char const* key) {
    return field(&data,key);
}
double number(Json const* data,char const* key,double fallback=0) {
    auto const* value=field(data,key);
    return value && value->is_number() && std::isfinite(value->get<double>()) ? value->get<double>() : fallback;
}
double number(Json const& data,char const* key,double fallback=0) {
    return number(&data,key,fallback);
}
// A tooltip probe against Java's fixed sample value (IJsonProperty.initComponents): the same
// AttachmentPropertyManager.eval a gun uses, including the modifier's Lua function.
int modifierDirection(gun::StaticModifier const& modifier,double sample,bool rounded=false) {
    auto result=gun::evaluateModifiers(sample,{modifier});
    if (!std::isfinite(result)) return 0;
    if (rounded) result=std::floor(result+.5); // Java Math.round
    return result>sample ? 1 : result<sample ? -1 : 0;
}
int modifierDirection(Json const* value,double sample,bool rounded=false) {
    return value && value->is_object() ? modifierDirection(gun::staticModifier(value),sample,rounded) : 0;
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
    if (auto const* push=field(raw,"recoil_push"); push && push->is_object()) line("§b","tooltip.tacz.attachment.recoil_push");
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
    auto const* ads=field(raw,"ads");
    auto adsMod=(ads && !ads->is_null()) ? gun::staticModifier(ads) : gun::StaticModifier{number(raw,"ads_addend"),0,1,false,{}};
    signedLine("ads",modifierDirection(adsMod,.2),false);
    probe("ammo_speed",300,true); probe("armor_ignore",.5,true); probe("damage",9,true);
    probe("effective_range",25,true);
    if (auto const* explode=field(field(raw,"explosion"),"explode"); explode && *explode==true) line("§6","tooltip.tacz.attachment.explosion");
    probe("head_shot",2,true);
    for (auto key:{"entity","block"}) if (auto const* ignite=field(field(raw,"ignite"),key); ignite && *ignite==true)
        line("§a",std::string("tooltip.tacz.attachment.ignite.")+key);
    auto const* inaccuracy=field(raw,"inaccuracy");
    auto inaccuracyMod=(inaccuracy && !inaccuracy->is_null()) ? gun::staticModifier(inaccuracy) : gun::StaticModifier{number(raw,"inaccuracy_addend"),0,1,false,{}};
    // Dispersion increase means accuracy decrease: Java deliberately reverses
    // the translation suffix as well as the green/red direction here.
    signedLine("inaccuracy",-modifierDirection(inaccuracyMod,5),true);
    for (auto key:{"aim_inaccuracy","sneak_inaccuracy","lie_inaccuracy"})
        signedLine(key,-modifierDirection(field(raw,key),5),true);
    probe("knockback",.2,true); probe("pierce",5,true,true);
    auto const* recoil=field(raw,"recoil");
    auto const* recoilModifier=field(raw,"recoil_modifier");
    for (auto key:{"pitch","yaw"}) {
        auto const* value=field(recoil,key);
        auto mod=(recoil && !recoil->is_null()) ? gun::staticModifier(value) : gun::StaticModifier{0,number(recoilModifier,key),1,false,{}};
        signedLine(key,modifierDirection(mod,1),false);
    }
    probe("rpm",300,true,true);
    auto const* silence=field(raw,"silence");
    auto const* distance=field(silence,"distance");
    auto distMod=(distance && !distance->is_null()) ? gun::staticModifier(distance) : gun::StaticModifier{number(silence,"distance_addend"),0,1,false,{}};
    auto soundDirection=modifierDirection(distMod,64,true); // Java default configuration (GunConfig:21)
    // Java 1.2.0 uses .increase in both branches (SilenceModifier:80-82).
    if (soundDirection) line(soundDirection>0 ? "§c" : "§a","tooltip.tacz.attachment.sound_distance.increase");
    if (auto const* useSilence=field(silence,"use_silence_sound"); useSilence && *useSilence==true) line("§a","tooltip.tacz.attachment.silence");
    auto const* weight=field(raw,"weight_modifier");
    auto weightMod=(weight && !weight->is_null()) ? gun::staticModifier(weight) : gun::StaticModifier{number(raw,"weight"),0,1,false,{}};
    signedLine("weight",modifierDirection(weightMod,.2),false);
    auto const* movement=field(raw,"movement_speed");
    for (auto const& [fieldName,key]:std::array<std::pair<char const*,char const*>,3>{{
        {"base","movement_speed"},{"aim","aim_speed"},{"reload","reload_speed"}}}) {
        auto amount=number(movement,fieldName); signedLine(key,amount>0 ? 1 : amount<0 ? -1 : 0,true);
    }
}

template<class Visitor>
void forEachSupportedGun(GunPackRegistry const& packs,AttachmentEntry const& entry,Visitor&& visit) {
    auto const& tags=packs.ruleTags();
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
std::vector<SupportedGunIcon> buildSupportedGunIcons(GunPackRegistry const& packs,ResourceId const& id) {
    std::vector<SupportedGunIcon> out;
    auto entry=packs.attachment(id);
    if (!entry) return out;
    forEachSupportedGun(packs,*entry,[&](ResourceId const& gun) {
        out.push_back({gun,itemIcon(packs,{ItemKind::Gun,gun})});
    });
    return out;
}
AttachmentRichTooltip buildAttachmentTooltip(GunPackRegistry const& packs,ResourceId const& id,std::string const& locale,
    TooltipState const& state,std::string const& customName,std::span<std::string const> lore,bool includeSupportedGuns) {
    auto entry=packs.attachment(id);
    auto out=attachmentText(packs,id,entry,locale,state,customName);
    if (entry && includeSupportedGuns) out.supportedGuns=buildSupportedGunIcons(packs,id);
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
std::optional<ResourceId> decodeTooltipIdentityMarker(std::string_view text) {
    constexpr std::string_view section="§";
    constexpr std::string_view reset="§r";
    constexpr size_t nibbleBytes=section.size()+1;
    if (auto const lineEnd=text.find('\n'); lineEnd!=std::string_view::npos) text=text.substr(0,lineEnd);
    if (!text.empty() && text.back()=='\r') text.remove_suffix(1);
    auto hexValue=[](char c) -> int {
        if (c>='0' && c<='9') return c-'0';
        if (c>='a' && c<='f') return 10+(c-'a');
        return -1;
    };
    size_t searchEnd=text.size();
    while (searchEnd>=reset.size()*2) {
        auto closePos=text.rfind(reset,searchEnd-reset.size());
        if (closePos==std::string_view::npos || closePos<reset.size()) break;
        auto openPos=text.rfind(reset,closePos-reset.size());
        if (openPos==std::string_view::npos) break;
        auto payload=text.substr(openPos+reset.size(),closePos-(openPos+reset.size()));
        if (!payload.empty() && payload.size()%(nibbleBytes*2)==0) {
            std::string decoded;
            decoded.reserve(payload.size()/(nibbleBytes*2));
            bool ok=true;
            for (size_t i=0;i<payload.size();i+=nibbleBytes*2) {
                if (payload.substr(i,section.size())!=section || payload.substr(i+nibbleBytes,section.size())!=section) {
                    ok=false;
                    break;
                }
                int hi=hexValue(payload[i+section.size()]);
                int lo=hexValue(payload[i+nibbleBytes+section.size()]);
                if (hi<0 || lo<0) {
                    ok=false;
                    break;
                }
                decoded.push_back(static_cast<char>((hi<<4)|lo));
            }
            if (ok) {
                if (auto parsed=ResourceId::parse(decoded)) return parsed;
            }
        }
        searchEnd=closePos;
    }
    return std::nullopt;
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
