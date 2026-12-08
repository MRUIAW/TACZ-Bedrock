#include "mod/TaczMod.h"
#include "tacz/api/resource/ResourceManager.h"

#include "ll/api/mod/RegisterHelper.h"

#include "api/EventRegistry.h"
#include "config/RuntimeConfig.h"

#include "server/BulletSystem.h"
#include "server/CollabPainting.h"
#include "server/CreativeCatalog.h"
#include "server/ServerProbe.h"
#include "server/Shooter.h"
#include "server/Refit.h"
#include "server/TaczBlocks.h"
#include "server/Workbench.h"
#include "server/HitInput.h"
#include "nbt/PackItem.h"
#include "nbt/StackLimitProbe.h"
#include "gun/MeleeProtocol.h"
#include "gun/AttachmentEffects.h"
#include "lua/ModifierScript.h"
#include "block/WorkbenchBlock.h"
#ifdef TACZ_CLIENT
#include "client/ClientApiTest.h"
#include "client/ClientProbe.h"
#include "client/BulletExperiment.h"
#include "client/gameplay/ClientShooter.h"
#include "client/render/BulletHoles.h"
#include "client/render/CollabPainting.h"
#include "client/render/GunRenderer.h"
#include "client/render/ScopeLensD3D12.h"
#include "client/render/ScopeTechProbe.h"
#include "client/render/TaczBlockRenderer.h"
#include "client/render/WorkbenchRenderer.h"
#include "client/render/SkinTextureSource.h"
#include "client/ui/AmmoStorageScreen.h"
#include "client/ui/GunHud.h"
#include "client/ui/GunSmithTableScreen.h"
#include "client/ui/ModalScene.h"
#include "client/ui/SettingsScreen.h"
#include "client/ui/RefitScreen.h"
#endif

namespace tacz {
namespace {

std::vector<std::filesystem::path> extraGunPackFolders() {
    auto const entries = api::resource::ResourceManager::getExtraEntries();
    std::vector<std::filesystem::path> folders;
    folders.reserve(entries.size());
    for (auto const& entry : entries) folders.push_back(entry.srcPath);
    return folders;
}

} // namespace

TaczMod& TaczMod::getInstance() {
    static TaczMod instance;
    return instance;
}

TaczMod::TaczMod()
    : mSelf(*ll::mod::NativeMod::current()),
      mGunPacks(std::make_shared<pack::GunPackRegistry>()),
      mGunPacksRaw(mGunPacks.get()) {}

std::shared_ptr<pack::GunPackRegistry const> TaczMod::gunPacksSnapshot() const {
    std::lock_guard lock(mGunPacksMutex);
    return mGunPacks;
}

bool TaczMod::initialGunPacksRetained() const {
    std::lock_guard lock(mGunPacksMutex);
    return !mRetiredPacks.empty() && mRetiredPacks.front()->generation() == 0;
}

bool TaczMod::load() {
    api::event::registerEventIds();
    gun::modifierScriptEval() = &lua::evalModifierScript;
    lua::setModifierScriptLog([this](std::string const& message) { getSelf().getLogger().warn("[modifier] {}", message); });
    auto const cfgDir = getSelf().getModDir() / "config";
    config::initializeServer(cfgDir);
#ifdef TACZ_CLIENT
    config::initializeClient(cfgDir);
    getSelf().getLogger().info("Loading TACZ {} (client)...", TACZ_VERSION);
    // Capture weak native skin identities before the dressing room / world initializes.
    // This observer never queries client/world services or uploads anything at the menu.
    client::render::enableSkinTextureSource();
    client::hud::load();
#else
    getSelf().getLogger().info("Loading TACZ {} (server)...", TACZ_VERSION);
#endif
    block::workbench::load();
    reloadGunPacks();
    server::creative::load();
    server::probe::load();
    return true;
}

void TaczMod::reloadGunPacks() {
    std::lock_guard reloadLock(mReloadMutex);
    loadGunPacks(extraGunPackFolders());
}

void TaczMod::refreshStartupGunPacks(bool finishStartup) {
    std::lock_guard reloadLock(mReloadMutex);
    if (!mStartupGunPacks) return;
    auto folders = extraGunPackFolders();
    if (folders.size() != mLoadedExtraFolders) loadGunPacks(folders);
    if (finishStartup) mStartupGunPacks = false;
}

void TaczMod::loadGunPacks(std::vector<std::filesystem::path> const& extraFolders) {
    auto& logger = getSelf().getLogger();
    // Build the fresh immutable registry completely off the reader/swap lock.
    auto next = std::make_shared<pack::GunPackRegistry>();
    next->loadFolders(
        gunPackDir(),
        extraFolders,
        [&](std::string const& msg) {
            if (msg.starts_with("[gun-assets] ") || msg.starts_with("[attachment-assets] ")) {
                logger.debug("{}", msg);
            } else {
                logger.info("{}", msg);
            }
        },
        [&](std::string const& msg) { logger.warn("{}", msg); }
    );
    {
        std::lock_guard lock(mGunPacksMutex);
        mRetiredPacks.push_back(mGunPacks);
        mGunPacks = std::move(next);
        mGunPacksRaw.store(mGunPacks.get(), std::memory_order_release);
        // Invalidate captured melee source values atomically with the new registry.
        gun::melee::packEpoch.fetch_add(1, std::memory_order_acq_rel);
    }
    mLoadedExtraFolders = extraFolders.size();
}

bool TaczMod::enable() {
    getSelf().getLogger().debug("Enabling...");
    refreshStartupGunPacks(true);
    getSelf().getLogger().debug("[api] {} event ids registered on the event bus", api::event::registerEventIds());
    nbt::enablePackItems();
    nbt::enableStackLimitProbe();
    server::probe::enable();
    server::hitinput::enable();
    server::bullet::enable();
    server::shooter::enable();
    server::refit::enable();
    block::workbench::enable();
    server::workbench::enable();
    server::blocks::enable();
    server::collabpainting::enable();
#ifdef TACZ_CLIENT
    client::probe::enable();
    client::apitest::enable();
    client::shooter::enable();
    client::bullet::enable();
    client::render::enable();
    client::scopelens::enable();
    client::scopeprobe::enable();
    client::collabpainting::enable();
    client::blockrender::enable();
    client::holes::enable();
    client::hud::enable();
    client::modal::enable();
    client::refit::enable();
    client::workbench::enable();
    client::ammostorage::enable();
    client::settings::enable();
#endif
    return true;
}

bool TaczMod::disable() {
    getSelf().getLogger().debug("Disabling...");
    nbt::disableStackLimitProbe();
    nbt::disablePackItems();
#ifdef TACZ_CLIENT
    client::settings::disable();
    client::ammostorage::disable();
    client::workbench::disable();
    client::refit::disable();
    client::modal::disable();
    client::hud::disable();
    client::holes::disable();
    client::blockrender::disable();
    client::collabpainting::disable();
    client::scopeprobe::disable();
    client::scopelens::disable();
    client::render::disable();
    client::shooter::disable();
    client::bullet::disable();
    client::apitest::disable();
    client::probe::disable();
#endif
    server::collabpainting::disable();
    server::blocks::disable();
    server::workbench::disable();
    block::workbench::disable();
    server::refit::disable();
    server::shooter::disable();
    server::hitinput::disable();
    server::bullet::disable();
    server::probe::disable();
    server::creative::disable();
    return true;
}

bool TaczMod::unload() {
    getSelf().getLogger().debug("Unloading...");
#ifdef TACZ_CLIENT
    client::hud::disable();
    client::refit::disable();
    client::render::disableSkinTextureSource();
#endif
    server::probe::disable();
    server::creative::disable();
    block::workbench::disable();
    lua::setModifierScriptLog({});
    gun::modifierScriptEval() = nullptr;
    return true;
}

} // namespace tacz

LL_REGISTER_MOD(tacz::TaczMod, tacz::TaczMod::getInstance());
