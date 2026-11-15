#include "client/ui/RefitScreen.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>
#include <vector>
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/client/ClientExitLevelEvent.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/event/input/MouseInputEvent.h"
#include "ll/api/event/render/UIRenderEvent.h"
#include "ll/api/input/KeyRegistry.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/game/IMinecraftGame.h"
#include "mc/client/gui/CaretMeasureData.h"
#include "mc/client/gui/Font.h"
#include "mc/client/gui/FontHandle.h"
#include "mc/client/gui/FontRepository.h"
#include "mc/client/gui/GuiData.h"
#include "mc/client/gui/TextMeasureData.h"
#include "mc/client/gui/screens/SceneFactory.h"
#include "mc/client/gui/screens/ScreenView.h"
#include "mc/client/gui/screens/UIScene.h"
#include "mc/client/gui/screens/interfaces/ISceneStack.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/input/MouseAction.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/locale/I18n.h"
#include "mc/locale/Localization.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/ItemStack.h"
#include "client/gameplay/ClientShooter.h"
#include "client/ui/ActionBar.h"
#include "gun/AttachmentCommand.h"
#include "gun/AttachmentInstall.h"
#include "gun/RefitProtocol.h"
#include "model/RefitScreenModel.h"
#include "mod/TaczMod.h"
#include "nbt/GunItem.h"
#include "nbt/PackItem.h"
#include "net/RefitPackets.h"
#include "pack/AttachmentCompatibility.h"

namespace tacz::client::refit {
namespace {
using Clock = std::chrono::steady_clock;
namespace mdl = tacz::model::refit;
namespace proto = tacz::gun::refit;
using mdl::Rect;

auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

struct Click { float x, y; };

constexpr float TextHeight = 8;
constexpr auto MessageDuration = std::chrono::seconds(4);
constexpr auto PendingTimeout = std::chrono::milliseconds(mdl::PendingTimeoutMs);
constexpr size_t InboxLimit = 16;

std::recursive_mutex mutex;
IClientInstance* client = nullptr;
LocalPlayer* openedPlayer = nullptr;
std::shared_ptr<AbstractScene> scene;
std::shared_ptr<AbstractScene> retired;
float inverseScale = 0;
bool closing = false;
std::optional<Click> pendingClick;
bool pendingEscape = false;
std::string autoReason;
int openedSlot = -1;
pack::ResourceId openedGun;

int selected = -1;
int page = 0;
proto::Pending pending;
uint64_t sequence = 0;
Clock::time_point pendingAt;
std::string message;
Clock::time_point messageUntil;

struct InventoryCache {
    std::string signature;
    std::vector<mdl::InventoryEntry> all;
} cache;
std::optional<gun::AttachmentTagTable> ruleTags;
uint64_t ruleTagsGeneration = 0;

std::mutex inboxMutex;
std::vector<proto::Result> inbox;
std::atomic<bool> accepting{false};

struct Stats {
    int opens = 0, closes = 0, keyDowns = 0, installs = 0, unloads = 0, timeouts = 0;
    int results[5] = {};
    bool hookExit = false, hookEntrance = false, hookBehind = false;
    int hookCodes[3] = {-1, -1, -1};
    bool keyRegistered = false;
    std::string keyName, lastExit = "none";
} stats;

std::atomic<bool> hooksReady{false};
ll::event::ListenerPtr listeners[5];

Bedrock::NotNullNonOwnerPtr<ISceneStack> sceneStack(IClientInstance& current) {
    return current.getSceneFactory().mUseClientInstanceStack ? current.getClientSceneStack() : current.getMainSceneStack();
}

bool ownsTop() {
    return client && scene && sceneStack(*client)->getTopScene() == scene.get();
}

void clearInbox() {
    std::lock_guard lock(inboxMutex);
    inbox.clear();
}

void clearState() {
    accepting = false;
    scene.reset();
    client = nullptr;
    openedPlayer = nullptr;
    pendingClick.reset();
    pendingEscape = false;
    closing = false;
    autoReason.clear();
    selected = -1;
    page = 0;
    pending.reset();
    message.clear();
    cache = {};
    clearInbox();
}

void fill(MinecraftUIRenderContext& context, Rect r, mce::Color color, float alpha) {
    if (r.w <= 0 || r.h <= 0) return;
    context.fillRectangle(RectangleArea{r.x, r.x + r.w, r.y, r.y + r.h}, color, alpha);
}

std::shared_ptr<Font> bitmapFont(FontRepository const& repo) {
    auto const& originals = repo.mOriginalMinecraftFonts.get();
    if (auto it = originals.find(repo.mDefaultFontId); it != originals.end() && it->second) return it->second;
    return repo.mFontHandle->mDefaultFont;
}

void text(MinecraftUIRenderContext& context, Font& font, float x, float y, std::string value, mce::Color color) {
    TextMeasureData const measure{1.f, 0, true, false, false, ::ui::TextAlignment::Left};
    CaretMeasureData const caret{-1, false};
    context.drawText(font, RectangleArea{x, x + 260, y, y + 10}, std::move(value), color, 1, ::ui::TextAlignment::Left, measure, caret);
}

std::string currentLocale() { return getI18n().getCurrentLanguage()->getFullLanguageCode(); }

std::string tr(std::string const& key, std::string const& locale) {
    return TaczMod::getInstance().gunPacks().localize(key, locale);
}

std::string slotLabel(int index, std::string const& locale) {
    return tr("tooltip.tacz.attachment." + std::string(gun::AttachmentTypes[static_cast<size_t>(index)].serialized), locale);
}

void setMessage(std::string value) {
    message = std::move(value);
    messageUntil = Clock::now() + MessageDuration;
}

bool attachmentLocked(ItemStack const& stack) {
    return gun::hasAttachmentLock([&](std::vector<std::string> const& path, std::string const& key, int mode) {
        return nbt::readNbt(stack.mUserData.get(), path, key, mode);
    });
}

struct View {
    nbt::GunItemState state;
    pack::GunEntry const* entry = nullptr;
    std::array<bool, mdl::SlotCount> allowed{}, installed{};
    std::array<std::string, mdl::SlotCount> installedName;
    std::string gunName;
    std::vector<mdl::InventoryEntry> list;
    int firstAllowed = -1;
};

bool emptyAttachment(std::string const& id) { return id.empty() || id == gun::EmptyAttachment; }

void refreshInventory(Player& player, View const& view, std::string const& locale) {
    auto const& packs = TaczMod::getInstance().gunPacks();
    int gunSlot = player.getSelectedItemSlot();
    auto gunId = view.state.gunId.toString();
    struct Raw { int slot, count; pack::ResourceId id; };
    std::vector<Raw> raw;
    auto signature = gunId + "|" + locale + "|" + std::to_string(packs.generation()) + "|" + std::to_string(gunSlot);
    auto& inventory = player.getInventory();
    int size = std::min(inventory.getContainerSize(), proto::MaxInventorySlot + 1);
    for (int slot = 0; slot < size; ++slot) {
        if (slot == gunSlot) continue;
        auto const& stack = inventory.getItem(slot);
        auto id = nbt::readAttachmentId(stack);
        if (!id || stack.getTypeName() != pack::itemType(pack::ItemKind::Attachment)) continue;
        raw.push_back({slot, static_cast<int>(stack.mCount), *id});
        signature += "|" + std::to_string(slot) + ":" + std::to_string(stack.mCount) + ":" + id->toString();
    }
    if (signature == cache.signature) return;
    cache.signature = std::move(signature);
    cache.all.clear();
    if (!ruleTags || ruleTagsGeneration != packs.generation()) {
        ruleTags = pack::attachmentRuleTags(packs);
        ruleTagsGeneration = packs.generation();
    }
    for (auto const& item : raw) {
        auto const* attachment = packs.attachment(item.id);
        if (!attachment) continue;
        auto type = gun::attachmentCommandType(attachment->index.type).value_or("");
        mdl::InventoryEntry entry;
        entry.slot = item.slot;
        entry.count = item.count;
        entry.isAttachment = !type.empty();
        entry.allowed = entry.isAttachment && gun::allowAttachment(gunId, item.id.toString(), type, *ruleTags, &view.entry->data.allowAttachmentTypes);
        entry.type = std::move(type);
        entry.sort = attachment->index.sort;
        entry.name = pack::itemName(packs, pack::ItemIdentity{pack::ItemKind::Attachment, item.id}, locale);
        cache.all.push_back(std::move(entry));
    }
}

std::optional<View> readView(Player& player, std::string const& locale) {
    auto const& packs = TaczMod::getInstance().gunPacks();
    auto state = nbt::readGun(player.getSelectedItem());
    if (!state) return std::nullopt;
    auto const* entry = packs.gun(state->gunId);
    if (!entry) return std::nullopt;
    View view;
    view.state = std::move(*state);
    view.entry = entry;
    view.gunName = pack::itemName(packs, pack::ItemIdentity{pack::ItemKind::Gun, view.state.gunId}, locale);
    for (int i = 0; i < mdl::SlotCount; ++i) {
        auto const& id = view.state.attachments[static_cast<size_t>(i)];
        view.allowed[i] = gun::allowAttachmentType(&entry->data.allowAttachmentTypes, gun::AttachmentTypes[static_cast<size_t>(i)].constant);
        view.installed[i] = view.allowed[i] && !emptyAttachment(id);
        if (view.allowed[i] && view.firstAllowed < 0) view.firstAllowed = i;
        if (!view.installed[i]) continue;
        auto parsed = pack::ResourceId::parse(id);
        view.installedName[static_cast<size_t>(i)] = parsed
            ? pack::itemName(packs, pack::ItemIdentity{pack::ItemKind::Attachment, *parsed}, locale) : id;
    }
    refreshInventory(player, view, locale);
    return view;
}

void send(LocalPlayer& player, View const& view, proto::Kind kind, int arg, std::string const& locale) {
    if (pending.busy()) return;
    if (!net::RefitRequestPacket::canSendToServer()) { setMessage(tr("gui.tacz.refit.unsupported", locale)); return; }
    if (player.mSentSelectedSlot != player.getSelectedItemSlot()) { setMessage(tr("gui.tacz.refit.stale", locale)); return; }
    proto::Request request{kind, sequence + 1, player.getSelectedItemSlot(), view.state.gunId.toString(), arg};
    if (!pending.expect(request)) return;
    sequence = request.sequence;
    pendingAt = Clock::now();
    message.clear();
    ++(kind == proto::Kind::Install ? stats.installs : stats.unloads);
    net::RefitRequestPacket{std::move(request)}.sendToServer();
}

void consumeResults(LocalPlayer& player, std::string const& locale) {
    std::vector<proto::Result> results;
    { std::lock_guard lock(inboxMutex); results.swap(inbox); }
    for (auto const& result : results) {
        if (!pending.accept(result)) continue;
        ++stats.results[static_cast<size_t>(result.status)];
        switch (result.status) {
        case proto::Status::Success: break;
        case proto::Status::NoSpace: {
            auto text = tr("gui.tacz.gun_refit.unload.no_space", locale);
            setMessage(text);
            ui::showActionBar(player, text);
            break;
        }
        case proto::Status::Refused: setMessage(tr("gui.tacz.refit.refused", locale)); break;
        case proto::Status::Stale: setMessage(tr("gui.tacz.refit.stale", locale)); break;
        case proto::Status::Error: setMessage(tr("gui.tacz.refit.error", locale)); break;
        }
    }
    if (pending.busy() && Clock::now() - pendingAt > PendingTimeout) {
        pending.reset();
        ++stats.timeouts;
        setMessage(tr("gui.tacz.refit.no_response", locale));
    }
}

void render(ll::event::UIRenderEvent& event) {
    auto& context = event.uiRenderContext();
    auto& view = event.screenView();
    glm::vec2 size = view.mSize;
    inverseScale = context.mClient.getGuiData()->mInvGuiScale;
    glm::vec2 pointer = view.mPointerLocationPrevious;
    auto layout = mdl::layout(size.x, size.y);
    fill(context, {0, 0, size.x, size.y}, mce::Color{0.f, 0.f, 0.f, 1.f}, .45f);
    fill(context, layout.panel, mce::Color{.08f, .08f, .1f, 1.f}, .9f);

    auto* player = client->getLocalPlayer();
    mdl::CloseInputs close;
    close.player = player && player == openedPlayer;
    if (close.player) {
        auto current = nbt::readGun(player->getSelectedItem());
        close.alive = player->isAlive() && !player->isDead();
        close.openedSlot = openedSlot;
        close.slot = player->getSelectedItemSlot();
        close.gun = current.has_value();
        close.sameGun = current && current->gunId == openedGun;
    }
    if (auto reason = mdl::closeReason(close); reason != mdl::CloseReason::None) {
        if (!closing) {
            closing = true;
            autoReason = mdl::closeReasonName(reason);
            pendingClick.reset();
            sceneStack(*client)->schedulePopScreen(1);
        }
        return;
    }

    auto locale = currentLocale();
    consumeResults(*player, locale);
    auto data = readView(*player, locale);
    if (!data) return;
    if (selected < 0 || selected >= mdl::SlotCount || !data->allowed[static_cast<size_t>(selected)]) { selected = data->firstAllowed; page = 0; }
    if (selected >= 0)
        data->list = mdl::installableList(cache.all, gun::AttachmentTypes[static_cast<size_t>(selected)].constant, player->getSelectedItemSlot());
    int total = static_cast<int>(data->list.size());
    page = mdl::clampPage(page, total);
    bool canSend = net::RefitRequestPacket::canSendToServer();
    bool enabled = canSend && !pending.busy() && !closing;

    mdl::HitState state;
    state.allowed = data->allowed; state.installed = data->installed;
    state.page = page; state.total = total;
    if (auto click = std::exchange(pendingClick, std::nullopt); click && !closing) {
        auto target = mdl::hit(layout, state, click->x, click->y);
        switch (target.kind) {
        case mdl::HitKind::Slot: selected = target.index; page = 0; break;
        case mdl::HitKind::Unload: if (enabled) send(*player, *data, proto::Kind::Unload, target.index, locale); break;
        case mdl::HitKind::Entry:
            if (enabled) send(*player, *data, proto::Kind::Install, data->list[static_cast<size_t>(mdl::pageBegin(page, total) + target.index)].slot, locale);
            break;
        case mdl::HitKind::PageUp: --page; break;
        case mdl::HitKind::PageDown: ++page; break;
        case mdl::HitKind::None: break;
        }
        if (selected >= 0)
            data->list = mdl::installableList(cache.all, gun::AttachmentTypes[static_cast<size_t>(selected)].constant, player->getSelectedItemSlot());
        total = static_cast<int>(data->list.size());
        page = mdl::clampPage(page, total);
        enabled = canSend && !pending.busy() && !closing;
        state.page = page; state.total = total;
    }
    auto hover = mdl::hit(layout, state, pointer.x, pointer.y);

    auto fontRepo = context.mClient.getMinecraftGame_DEPRECATED().getFontRepository();
    auto fontPtr = bitmapFont(*fontRepo);
    if (!fontPtr) return;
    auto& font = *fontPtr;
    auto measure = [&](std::string const& value) { return static_cast<float>(context.getLineLength(font, value, 1, false)); };
    auto fit = [&](std::string value, float width) { return mdl::fitText(std::move(value), width, measure); };

    mce::Color const White{1.f, 1.f, 1.f, 1.f}, Gray{.62f, .62f, .66f, 1.f}, Dim{.4f, .4f, .44f, 1.f};
    mce::Color const Green{.55f, 1.f, .55f, 1.f}, Yellow{1.f, .85f, .3f, 1.f}, Red{1.f, .45f, .45f, 1.f};
    mce::Color const RowColor{.15f, .15f, .19f, 1.f}, RowHover{.24f, .24f, .32f, 1.f}, RowSelected{.18f, .32f, .55f, 1.f};
    mce::Color const RowOff{.1f, .1f, .12f, 1.f}, ButtonColor{.2f, .2f, .26f, 1.f}, ButtonHover{.4f, .22f, .22f, 1.f};

    struct TextOp { float x, y; std::string value; mce::Color color; };
    std::vector<TextOp> texts;
    auto put = [&](Rect r, float inset, std::string value, mce::Color color) {
        if (r.w <= 0 || r.h <= 0) return;
        value = fit(std::move(value), r.w - 2 * inset);
        if (value.empty()) return;
        texts.push_back({r.x + inset, r.y + std::floor((r.h - TextHeight) / 2), std::move(value), color});
    };
    auto centered = [&](Rect r, std::string value, mce::Color color) {
        value = fit(std::move(value), r.w - 2);
        if (value.empty() || r.h <= 0) return;
        texts.push_back({r.x + std::floor((r.w - measure(value)) / 2), r.y + std::floor((r.h - TextHeight) / 2), std::move(value), color});
    };

    put(layout.title, 0, tr("gui.tacz.refit.title", locale), White);
    put(layout.gunName, 2, data->gunName, Yellow);

    auto unloadLabel = tr("tooltip.tacz.refit.unload", locale);
    auto none = tr("tooltip.tacz.attachment.none", locale);
    for (int i = 0; i < mdl::SlotCount; ++i) {
        auto const& row = layout.slotRows[static_cast<size_t>(i)];
        bool allowed = data->allowed[static_cast<size_t>(i)], installed = data->installed[static_cast<size_t>(i)];
        bool rowHover = hover.kind == mdl::HitKind::Slot && hover.index == i;
        fill(context, row, !allowed ? RowOff : i == selected ? RowSelected : rowHover ? RowHover : RowColor, 1.f);
        float unloadWidth = installed ? layout.unloadButtons[static_cast<size_t>(i)].w + 2 : 0;
        Rect textArea{row.x, row.y, std::max(0.f, row.w - unloadWidth), row.h};
        auto name = installed ? data->installedName[static_cast<size_t>(i)] : none;
        put(textArea, 3, slotLabel(i, locale) + ": " + name, !allowed ? Dim : installed ? Green : Gray);
        if (installed) {
            auto const& button = layout.unloadButtons[static_cast<size_t>(i)];
            bool over = enabled && hover.kind == mdl::HitKind::Unload && hover.index == i;
            fill(context, button, !enabled ? RowOff : over ? ButtonHover : ButtonColor, 1.f);
            centered(button, unloadLabel, enabled ? White : Dim);
        }
    }

    bool pager = mdl::pageCount(total) > 1;
    if (selected >= 0) {
        Rect header = layout.listHeader;
        if (pager) header.w = std::max(0.f, layout.pageLabel.x - header.x - 2);
        put(header, 0, slotLabel(selected, locale), White);
    }
    int rows = mdl::pageSize(page, total);
    for (int i = 0; i < rows; ++i) {
        auto const& row = layout.listRows[static_cast<size_t>(i)];
        bool over = enabled && hover.kind == mdl::HitKind::Entry && hover.index == i;
        fill(context, row, !enabled ? RowOff : over ? RowHover : RowColor, 1.f);
        put(row, 3, data->list[static_cast<size_t>(mdl::pageBegin(page, total) + i)].name, enabled ? White : Dim);
    }
    if (!rows) put(layout.listRows[0], 3, tr(selected >= 0 ? "gui.tacz.refit.no_installable" : "gui.tacz.refit.no_slots", locale), Gray);
    if (pager) {
        bool up = page > 0, down = page + 1 < mdl::pageCount(total);
        fill(context, layout.pageUp, !up ? RowOff : hover.kind == mdl::HitKind::PageUp ? RowHover : ButtonColor, 1.f);
        fill(context, layout.pageDown, !down ? RowOff : hover.kind == mdl::HitKind::PageDown ? RowHover : ButtonColor, 1.f);
        centered(layout.pageUp, tr("gui.tacz.refit.page_up", locale), up ? White : Dim);
        centered(layout.pageDown, tr("gui.tacz.refit.page_down", locale), down ? White : Dim);
        centered(layout.pageLabel, std::to_string(page + 1) + "/" + std::to_string(mdl::pageCount(total)), Gray);
    }

    if (!canSend) put(layout.message, 0, tr("gui.tacz.refit.unsupported", locale), Red);
    else if (!message.empty() && Clock::now() < messageUntil) put(layout.message, 0, message, Yellow);

    context.flushImages(White, 1, HashedString{"ui_fillColor"});
    for (auto& op : texts) text(context, font, op.x, op.y, std::move(op.value), op.color);
    context.flushText(0, std::nullopt);
}

class RefitResultHandler final : public ll::network::PacketHandlerBase<RefitResultHandler, net::RefitResultPacket> {
public:
    void handlePacket(NetworkIdentifier const&, NetEventCallback&, ll::network::PacketSide, net::RefitResultPacket const& packet) const {
        if (!accepting || !packet.result || !proto::valid(*packet.result)) return;
        std::lock_guard lock(inboxMutex);
        if (inbox.size() < InboxLimit) inbox.push_back(*packet.result);
    }
};

LL_TYPE_INSTANCE_HOOK(RefitWorldBehind, ll::memory::HookPriority::Normal, UIScene, &UIScene::$renderGameBehind, bool) {
    std::lock_guard lock(mutex);
    if (scene.get() == reinterpret_cast<AbstractScene*>(this)) return true;
    return origin();
}

LL_TYPE_INSTANCE_HOOK(RefitSceneExit, ll::memory::HookPriority::Normal, UIScene, &UIScene::$onScreenExit,
    void, bool isPopping, bool doScreenTransitions, std::shared_ptr<AbstractScene> pushedScene) {
    bool owned;
    {
        std::lock_guard lock(mutex);
        owned = scene.get() == reinterpret_cast<AbstractScene*>(this);
    }
    origin(isPopping, owned ? false : doScreenTransitions, std::move(pushedScene));
    if (owned && isPopping) {
        std::lock_guard lock(mutex);
        if (scene.get() == reinterpret_cast<AbstractScene*>(this)) {
            ++stats.closes;
            stats.lastExit = pendingEscape ? "escape" : autoReason.empty() ? "popped" : autoReason;
            logger().info("[refit] closed n={} reason={} installs={} unloads={} results=success:{} refused:{} nospace:{} stale:{} error:{} timeouts={}",
                stats.closes, stats.lastExit, stats.installs, stats.unloads, stats.results[0], stats.results[1], stats.results[2],
                stats.results[3], stats.results[4], stats.timeouts);
            retired = scene;
            clearState();
        }
    }
}

LL_TYPE_INSTANCE_HOOK(RefitSceneEntrance, ll::memory::HookPriority::Normal, UIScene, &UIScene::$onScreenEntrance,
    void, bool isRevisiting, bool doScreenTransitions) {
    bool owned;
    {
        std::lock_guard lock(mutex);
        owned = scene.get() == reinterpret_cast<AbstractScene*>(this);
    }
    origin(isRevisiting, owned ? false : doScreenTransitions);
}

bool installHooks() {
    int code = -1;
    try { code = RefitWorldBehind::hook(); } catch (...) { code = -1; }
    stats.hookCodes[0] = code; stats.hookBehind = code == 0;
    code = -1;
    try { code = RefitSceneExit::hook(); } catch (...) { code = -1; }
    stats.hookCodes[1] = code; stats.hookExit = code == 0;
    code = -1;
    try { code = RefitSceneEntrance::hook(); } catch (...) { code = -1; }
    stats.hookCodes[2] = code; stats.hookEntrance = code == 0;
    logger().info("[refit] hooks renderGameBehind={} code={} onScreenExit={} code={} onScreenEntrance={} code={}",
        stats.hookBehind, stats.hookCodes[0], stats.hookExit, stats.hookCodes[1], stats.hookEntrance, stats.hookCodes[2]);
    return stats.hookBehind && stats.hookExit && stats.hookEntrance;
}

void removeHooks() {
    if (stats.hookBehind) RefitWorldBehind::unhook();
    if (stats.hookExit) RefitSceneExit::unhook();
    if (stats.hookEntrance) RefitSceneEntrance::unhook();
    stats.hookBehind = stats.hookExit = stats.hookEntrance = false;
}

void registerCommand() {
    auto& command = ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand("tacz", "TACZ client");
    command.overload().text("refit").execute([](CommandOrigin const&, CommandOutput& output) {
        std::lock_guard lock(mutex);
        if (!hooksReady) return output.error("Refit screen unavailable: required hooks failed (see [refit] in the client log)");
        auto instance = ll::service::getClientInstance();
        if (!instance) return output.error("Refit screen: no client instance");
        open(*instance);
        output.success("TACZ refit: " + status());
    });
}

} // namespace

void open(IClientInstance& current) {
    std::lock_guard lock(mutex);
    if (!hooksReady) { logger().warn("[refit] open refused: hooks not ready"); return; }
    if (scene) return;
    auto* player = current.getLocalPlayer();
    auto held = player ? nbt::readGun(player->getSelectedItem()) : std::nullopt;
    mdl::OpenInputs inputs;
    inputs.player = player != nullptr;
    inputs.hud = inputs.player && current.getScreenName().starts_with("hud_screen");
    inputs.spectator = inputs.player && player->isSpectator();
    inputs.gun = held && TaczMod::getInstance().gunPacks().gun(held->gunId);
    inputs.locked = inputs.gun && attachmentLocked(player->getSelectedItem());
    inputs.charging = inputs.gun && shooter::animationTiming().charging;
    if (auto refusal = mdl::openRefusal(inputs); refusal != mdl::OpenRefusal::None) {
        logger().info("[refit] open refused: reason={} screen={}", mdl::openRefusalName(refusal), current.getScreenName());
        if (refusal == mdl::OpenRefusal::NoGun) ui::showActionBar(*player, tr("gui.tacz.refit.no_gun", currentLocale()));
        return;
    }
    scene = current.getSceneFactory().createCommonDialogInfoScreen("TACZ", "");
    if (!scene) { logger().warn("[refit] createCommonDialogInfoScreen returned null"); return; }
    client = &current;
    openedPlayer = player;
    openedSlot = player->getSelectedItemSlot();
    openedGun = held->gunId;
    closing = false; pendingClick.reset(); pendingEscape = false; autoReason.clear();
    selected = -1; page = 0; message.clear(); pending.reset(); cache = {};
    clearInbox();
    accepting = true;
    ++stats.opens;
    sceneStack(current)->pushScreen(scene, false);
    logger().info("[refit] opened n={} screen={} gun={} slot={}", stats.opens, current.getScreenName(), openedGun.toString(), openedSlot);
}

std::string status() {
    std::lock_guard lock(mutex);
    return "opens=" + std::to_string(stats.opens) + " closes=" + std::to_string(stats.closes) + " installs=" + std::to_string(stats.installs)
        + " unloads=" + std::to_string(stats.unloads) + " timeouts=" + std::to_string(stats.timeouts);
}

void load() {
    try {
        auto& key = ll::input::KeyRegistry::getInstance().getOrCreateKey("tacz_refit", {'Z'});
        key.registerButtonDownHandler([](FocusImpact focus, IClientInstance& current) {
            ++stats.keyDowns;
            logger().info("[refit] key down n={} focus={} screen={}", stats.keyDowns, static_cast<int>(focus), current.getScreenName());
            open(current);
        });
        stats.keyRegistered = true;
        stats.keyName = key.getFullName();
    } catch (...) { stats.keyRegistered = false; }
    logger().info("[refit] key at load: registered={} name={} default=Z", stats.keyRegistered, stats.keyName);
}

void enable() {
    hooksReady = installHooks();
    auto& bus = ll::event::EventBus::getInstance();

    listeners[0] = bus.emplaceListener<ll::event::ClientCommandRegisterEvent>([](auto&) { registerCommand(); });

    auto& registry = ll::input::KeyRegistry::getInstance();
    logger().info("[refit] key at enable: registered={} hasKey={} registeredKeys={} hooksReady={}",
        stats.keyRegistered, registry.hasKey("tacz_refit"), registry.getRegisteredKeys().size(), hooksReady.load());

    listeners[1] = bus.emplaceListener<ll::event::BeforeUIRenderEvent>([](ll::event::BeforeUIRenderEvent& event) {
        std::lock_guard lock(mutex);
        if (!scene || !client || &event.uiRenderContext().mClient != client) return;
        if (!ownsTop()) return;
        event.cancel();
        render(event);
    });

    listeners[2] = bus.emplaceListener<ll::event::input::MouseInputEvent>([](ll::event::input::MouseInputEvent& event) {
        std::lock_guard lock(mutex);
        if (!ownsTop()) return;
        if (event.actionButtonId() == MouseAction::ActionMove || event.actionButtonId() == MouseAction::ActionMoveRelative) return;
        if (event.actionButtonId() == MouseAction::ActionLeft && event.buttonData() == MouseAction::DataDown
            && inverseScale > 0 && std::isfinite(inverseScale)) {
            pendingClick = Click{event.x() * inverseScale, event.y() * inverseScale};
            event.cancel();
            return;
        }
        if (event.buttonData() != MouseAction::DataUp) event.cancel();
    });

    listeners[3] = bus.emplaceListener<ll::event::input::KeyInputEvent>([](ll::event::input::KeyInputEvent& event) {
        std::lock_guard lock(mutex);
        if (!ownsTop()) return;
        if (event.isDown() && event.keyCode() == 0x1B) {
            event.cancel();
            if (closing) return;
            pendingEscape = true;
            closing = true;
            sceneStack(*client)->schedulePopScreen(1);
        }
    });

    listeners[4] = bus.emplaceListener<ll::event::ClientExitLevelEvent>([](auto&) {
        std::lock_guard lock(mutex);
        clearState();
    });
}

void disable() {
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& listener : listeners) {
        if (listener) bus.removeListener(listener);
        listener = nullptr;
    }
    std::lock_guard lock(mutex);
    removeHooks();
    hooksReady = false;
    clearState();
    retired.reset();
}
} // namespace tacz::client::refit
