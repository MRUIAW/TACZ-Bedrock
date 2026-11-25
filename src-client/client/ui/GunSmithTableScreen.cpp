#include "client/ui/GunSmithTableScreen.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <fmt/format.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <stb_image.h>

#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/event/client/ClientExitLevelEvent.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/event/input/MouseInputEvent.h"
#include "ll/api/event/render/UIRenderEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/network/packet/Packet.h"
#include "ll/api/service/TargetedBedrock.h"
#include "ll/api/thread/ClientThreadExecutor.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/game/IMinecraftGame.h"
#include "mc/client/gui/CaretMeasureData.h"
#include "mc/client/gui/Font.h"
#include "mc/client/gui/FontHandle.h"
#include "mc/client/gui/FontRepository.h"
#include "mc/client/gui/GuiData.h"
#include "mc/client/gui/TextMeasureData.h"
#include "mc/client/gui/screens/ScreenView.h"
#include "mc/client/gui/screens/UIScene.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/renderer/actor/ItemRenderer.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/core/container/Blob.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/image/Image.h"
#include "mc/deps/core/image/ImageFormat.h"
#include "mc/deps/core/image/ImageUsage.h"
#include "mc/deps/core/math/AlphaUsage.h"
#include "mc/deps/core/resource/ResourceFileSystem.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/core_graphics/ImageBuffer.h"
#include "mc/deps/core_graphics/TextureSetLayerType.h"
#include "mc/deps/input/MouseAction.h"
#include "mc/deps/input/RectangleArea.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTexture.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/deps/minecraft_renderer/renderer/IsMissingTexture.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/locale/I18n.h"
#include "mc/locale/Localization.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/Item.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/item/ItemTag.h"
#include "mc/world/item/registry/ItemRegistryManager.h"
#include "mc/world/item/registry/ItemRegistryRef.h"

#include "client/gameplay/ClientShooter.h"
#include "client/ui/ActionBar.h"
#include "client/ui/GunHud.h"
#include "client/ui/ModalScene.h"
#include "client/ui/RefitSounds.h"
#include "client/ui/UiImages.h"
#include "gun/AttachmentRules.h"
#include "gun/SlotAdapters.h"
#include "gun/WorkbenchCraft.h"
#include "mod/TaczMod.h"
#include "model/AttachmentPlacement.h"
#include "model/AttachmentRenderState.h"
#include "model/GeoModel.h"
#include "model/GunModelRules.h"
#include "model/ItemFrameTransform.h"
#include "model/WorkbenchRender.h"
#include "nbt/GunItem.h"
#include "nbt/GunNbt.h"
#include "nbt/PackItem.h"
#include "net/WorkbenchPackets.h"
#include "pack/AttachmentAssets.h"
#include "pack/GunDisplay.h"
#include "pack/GunPackParser.h"
#include "pack/ItemTooltip.h"
#include "pack/PackItems.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

namespace tacz::client::workbench {
namespace {

using Clock = std::chrono::steady_clock;
namespace wb = tacz::gun::workbench;

auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

const std::string MainTexture = "assets/tacz/textures/gui/gun_smith_table.png";
const std::string SideTexture = "assets/tacz/textures/gui/gun_smith_table_side.png";
constexpr float   TexSize     = 256.f;
constexpr float   GuiWidth    = 344.f;
constexpr float   GuiHeight   = 186.f;
constexpr int     TabsPerPage = 7;
constexpr int     RowsPerPage = 6;
constexpr int     PackRowsMax = 9;
constexpr uint32_t PreviewTexW = 256;
constexpr uint32_t PreviewTexH = 198;
constexpr auto    CraftTimeout = std::chrono::seconds(3);

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct Click {
    float x = 0, y = 0;
};

struct WheelEvent {
    float x = 0, y = 0;
    int   delta = 0; // > 0 up, < 0 down
};

std::recursive_mutex mutex;

IClientInstance*               client       = nullptr;
LocalPlayer*                   openedPlayer = nullptr;
std::shared_ptr<AbstractScene> scene;
pack::ResourceId               openedBlockId{"tacz", "gun_smith_table"};
int32_t                        openedX = 0, openedY = 0, openedZ = 0;
bool                           openedTableFilterEnabled = true;
float                          inverseScale = 0.f;
bool                           closing      = false;

std::optional<Click>      pendingClick;
std::optional<WheelEvent> pendingWheel;

// UI selection & filter state
int                              typePage        = 0;
int                              indexPage       = 0;
std::optional<pack::ResourceId>  selectedType;
std::optional<pack::ResourceId>  selectedRecipeId;
int                              previewScale    = 70;
bool                             filterEnabled   = false;
bool                             searchFocused   = false;
std::string                      searchText;
bool                             byHandFilter    = false;
int                              packScroll      = 0;
std::vector<std::string>         allNamespaces;
std::set<std::string>            selectedNamespaces;
bool                             namespacesInit  = false;
bool                             needsReclassify = true;

// Cached classification & material counts
std::vector<wb::ClassifiedTab>    classifiedTabs;
uint64_t                          classifiedGen   = 0;
std::string                       classifiedLocale;
std::string                       inventorySig;
std::vector<int>                  materialHaveCounts;
bool                              craftMaterialsOk = false;

// Cached candidate stacks for selected recipe's materials (cleared on close/exit/reload)
struct MaterialCandidates {
    std::vector<ItemStack> stacks;
    std::string            fallbackLabel;
};
std::optional<pack::ResourceId>     candidatesRecipeId;
uint64_t                            candidatesGen = 0;
std::vector<MaterialCandidates>     materialCandidates;
std::map<std::string, ItemStack>    customIconStacks; // keyed by Bedrock item id
std::map<std::string, glm::vec2>    pngDimensions;    // pack/builtin icon path -> (w, h)

// Cached 3D model layers & dynamic preview texture state
struct PreviewModelCache {
    std::optional<pack::ResourceId>              recipeId;
    uint64_t                                     generation = 0;
    bool                                         has3dModel = false;
    std::vector<model::workbench::PreviewLayer>  layers;
};
PreviewModelCache                 previewModelCache;
std::weak_ptr<mce::TextureGroup>  previewTexOwner;
std::unique_ptr<ResourceLocation> previewTexLoc;
std::optional<mce::TexturePtr>    previewTexPtr;
uint64_t                          previewWorldToken     = 0;
uint64_t                          previewTexSerial      = 0;
std::optional<pack::ResourceId>   previewTexRecipeId;
uint64_t                          previewTexGen         = 0;
int                               previewTexScale       = -1;
int                               previewTexAngleBucket = -1;

void clearPreviewTexture() {
    if (auto owner = previewTexOwner.lock()) {
        if (previewTexLoc) owner->unloadTexture(*previewTexLoc, false);
    }
    previewTexPtr.reset();
    previewTexLoc.reset();
    previewTexOwner.reset();
    previewWorldToken     = 0;
    previewTexRecipeId.reset();
    previewTexGen         = 0;
    previewTexScale       = -1;
    previewTexAngleBucket = -1;
}

// Craft protocol state
uint64_t          craftSequence = 0;
bool              craftPending  = false;
Clock::time_point craftSentAt{};

std::mutex                              resultInboxMutex;
std::vector<wb::wire::CraftResultMsg>   resultInbox;
std::atomic<bool>                       accepting{false};

// Multi-view render deduplication (same pattern as RefitScreen)
Clock::time_point renderWindow = Clock::now();
int               renderSeen = 0, renderOurs = 0;
bool              renderDrawAll = false;
constexpr int     RenderFallbackMinCalls = 30;

ll::event::ListenerPtr listeners[4];

bool ownsTop() { return client && scene && modal::isTop(*client, scene.get()); }

void clearItemCaches() {
    materialCandidates.clear();
    candidatesRecipeId.reset();
    candidatesGen = 0;
    customIconStacks.clear();
    previewModelCache = {};
    clearPreviewTexture();
}

void clearResultInbox() {
    std::lock_guard lock(resultInboxMutex);
    resultInbox.clear();
}

void clearState() {
    accepting = false;
    scene.reset();
    client       = nullptr;
    openedPlayer             = nullptr;
    openedTableFilterEnabled = true;
    closing                  = false;
    pendingClick.reset();
    pendingWheel.reset();
    typePage      = 0;
    indexPage     = 0;
    selectedType.reset();
    selectedRecipeId.reset();
    previewScale    = 70;
    filterEnabled   = false;
    searchFocused   = false;
    searchText.clear();
    byHandFilter    = false;
    packScroll      = 0;
    allNamespaces.clear();
    selectedNamespaces.clear();
    namespacesInit  = false;
    needsReclassify = true;
    classifiedTabs.clear();
    classifiedGen = 0;
    classifiedLocale.clear();
    inventorySig.clear();
    materialHaveCounts.clear();
    craftMaterialsOk = false;
    craftPending     = false;
    clearItemCaches();
    clearResultInbox();
}

std::string currentLocale() { return getI18n().getCurrentLanguage()->getFullLanguageCode(); }

std::string tr(pack::GunPackRegistry const& packs, std::string const& key, std::string const& locale) {
    return packs.localize(key, locale);
}

std::string formatIntPlaceholder(std::string text, int value) {
    for (std::string_view marker : {"%d", "%s"}) {
        if (auto pos = text.find(marker); pos != std::string::npos) {
            text.replace(pos, marker.size(), std::to_string(value));
            break;
        }
    }
    return text;
}

std::shared_ptr<Font> bitmapFont(FontRepository const& repo) {
    auto const& originals = repo.mOriginalMinecraftFonts.get();
    if (auto it = originals.find(repo.mDefaultFontId); it != originals.end() && it->second) return it->second;
    return repo.mFontHandle->mDefaultFont;
}

mce::Color colorHex(uint32_t rgb, float alpha = 1.f) {
    return mce::Color{
        static_cast<float>((rgb >> 16) & 0xFFu) / 255.f,
        static_cast<float>((rgb >> 8) & 0xFFu) / 255.f,
        static_cast<float>(rgb & 0xFFu) / 255.f,
        alpha,
    };
}

void fillRect(MinecraftUIRenderContext& context, Rect r, mce::Color color, float alpha = 1.f) {
    if (r.w <= 0 || r.h <= 0) return;
    context.fillRectangle(RectangleArea{r.x, r.x + r.w, r.y, r.y + r.h}, color, alpha);
}

void drawBorder(MinecraftUIRenderContext& context, Rect r, float t, mce::Color color, float alpha = 1.f) {
    fillRect(context, {r.x, r.y, r.w, t}, color, alpha);
    fillRect(context, {r.x, r.y + r.h - t, r.w, t}, color, alpha);
    fillRect(context, {r.x, r.y + t, t, r.h - 2.f * t}, color, alpha);
    fillRect(context, {r.x + r.w - t, r.y + t, t, r.h - 2.f * t}, color, alpha);
}

bool drawSprite(
    MinecraftUIRenderContext& context,
    std::string const&        path,
    Rect                      dest,
    float                     u,
    float                     v,
    float                     uw,
    float                     vh,
    float                     alpha = 1.f
) {
    if (dest.w <= 0 || dest.h <= 0) return false;
    return hud::drawUiImage(
        context,
        path,
        {dest.x, dest.y},
        {dest.w, dest.h},
        mce::Color{1.f, 1.f, 1.f, 1.f},
        alpha,
        {u / TexSize, v / TexSize},
        {uw / TexSize, vh / TexSize}
    );
}

glm::vec2 pngSize(pack::GunPackRegistry const& packs, std::string const& path) {
    if (auto it = pngDimensions.find(path); it != pngDimensions.end()) return it->second;
    glm::vec2 dim{16.f, 16.f};
    if (auto bytes = packs.readFile(path); bytes && bytes->size() >= 24) {
        auto const* b = reinterpret_cast<unsigned char const*>(bytes->data());
        if (b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G') {
            uint32_t const w = (uint32_t(b[16]) << 24) | (uint32_t(b[17]) << 16) | (uint32_t(b[18]) << 8) | uint32_t(b[19]);
            uint32_t const h = (uint32_t(b[20]) << 24) | (uint32_t(b[21]) << 16) | (uint32_t(b[22]) << 8) | uint32_t(b[23]);
            if (w > 0 && h > 0) dim = {static_cast<float>(w), static_cast<float>(h)};
        }
    }
    pngDimensions.emplace(path, dim);
    return dim;
}

void drawPackIconFitted(
    MinecraftUIRenderContext&    context,
    pack::GunPackRegistry const& packs,
    std::string const&           iconPath,
    Rect                         box
) {
    if (iconPath.empty() || box.w <= 0 || box.h <= 0) return;
    glm::vec2 const dim = pngSize(packs, iconPath);
    float const aspect  = dim.x / std::max(1.f, dim.y);
    float       dw      = box.w;
    float       dh      = dw / aspect;
    if (dh > box.h) {
        dh = box.h;
        dw = dh * aspect;
    }
    float const dx = box.x + (box.w - dw) * 0.5f;
    float const dy = box.y + (box.h - dh) * 0.5f;
    hud::drawUiImage(context, iconPath, {dx, dy}, {dw, dh}, mce::Color{1.f, 1.f, 1.f, 1.f}, 1.f);
}

ItemStack const* resolveCustomIconStack(std::string const& rawItemId) {
    if (rawItemId.empty()) return nullptr;
    if (auto it = customIconStacks.find(rawItemId); it != customIconStacks.end()) {
        return it->second.isNull() ? nullptr : &it->second;
    }
    std::string const mapped = wb::mapJavaItemToBedrock(rawItemId);
    ItemStack stack;
    auto reg = ItemRegistryManager::getItemRegistry();
    if (auto item = reg.lookupByName(HashedString{mapped})) {
        stack.reinit(*item, 1, 0);
    } else if (auto orig = reg.lookupByName(HashedString{wb::normalizeItemId(rawItemId)})) {
        stack.reinit(*orig, 1, 0);
    } else {
        stack.reinit(mapped, 1, 0);
    }
    auto [it, _] = customIconStacks.emplace(rawItemId, std::move(stack));
    return it->second.isNull() ? nullptr : &it->second;
}

void ensureMaterialCandidates(pack::GunPackRegistry const& packs, pack::WorkbenchRecipe const* recipe) {
    if (!recipe) {
        materialCandidates.clear();
        candidatesRecipeId.reset();
        return;
    }
    if (candidatesRecipeId && *candidatesRecipeId == recipe->id && candidatesGen == packs.generation()) return;

    materialCandidates.clear();
    candidatesRecipeId = recipe->id;
    candidatesGen      = packs.generation();

    auto reg = ItemRegistryManager::getItemRegistry();
    for (auto const& mat : recipe->materials) {
        MaterialCandidates entry;
        std::set<std::string> seenNames;
        auto pushUnique = [&](ItemStack&& s) {
            if (s.isNull()) return;
            std::string const name = s.getTypeName();
            if (seenNames.insert(name).second) entry.stacks.push_back(std::move(s));
        };

        for (auto const& opt : mat.options) {
            if (entry.fallbackLabel.empty()) entry.fallbackLabel = opt.isTag ? ("#" + opt.id) : opt.id;
            if (!opt.isTag) {
                std::string const mapped = wb::mapJavaItemToBedrock(opt.id);
                ItemStack s;
                if (auto item = reg.lookupByName(HashedString{mapped})) {
                    s.reinit(*item, 1, 0);
                } else {
                    s.reinit(mapped, 1, 0);
                }
                if (s.isNull()) s.reinit(wb::normalizeItemId(opt.id), 1, 0);
                pushUnique(std::move(s));
            } else {
                auto resolved = wb::resolveTag(opt.id);
                if (resolved.nativeTag) {
                    auto byTag = reg.lookupByTag(ItemTag{HashedString{*resolved.nativeTag}});
                    std::vector<Item const*> sorted(byTag.begin(), byTag.end());
                    std::sort(sorted.begin(), sorted.end(), [](Item const* a, Item const* b) {
                        return a->mRawNameId.get().getString() < b->mRawNameId.get().getString();
                    });
                    for (Item const* itemPtr : sorted) {
                        if (!itemPtr) continue;
                        ItemStack s;
                        s.reinit(*itemPtr, 1, 0);
                        pushUnique(std::move(s));
                    }
                }
                if (entry.stacks.empty()) {
                    for (auto const& itemId : resolved.items) {
                        ItemStack s;
                        if (auto item = reg.lookupByName(HashedString{itemId})) {
                            s.reinit(*item, 1, 0);
                        } else {
                            s.reinit(itemId, 1, 0);
                        }
                        pushUnique(std::move(s));
                    }
                }
                if (entry.stacks.empty()) {
                    auto byRaw = reg.lookupByTag(ItemTag{HashedString{opt.id}});
                    for (Item const* itemPtr : byRaw) {
                        if (!itemPtr) continue;
                        ItemStack s;
                        s.reinit(*itemPtr, 1, 0);
                        pushUnique(std::move(s));
                    }
                }
            }
        }
        materialCandidates.push_back(std::move(entry));
    }
}

void initNamespacesIfNeeded(pack::GunPackRegistry const& packs) {
    if (namespacesInit && classifiedGen == packs.generation()) return;
    std::set<std::string> nsSet;
    for (auto const& [id, recipe] : packs.recipes()) {
        if (wb::isRecipeAllowedOnTable(packs, openedBlockId, recipe, openedTableFilterEnabled)) {
            nsSet.insert(id.ns);
        }
    }
    allNamespaces.assign(nsSet.begin(), nsSet.end());
    std::sort(allNamespaces.begin(), allNamespaces.end(), [](std::string const& a, std::string const& b) {
        return wb::namespaceBefore(a, b);
    });
    if (!namespacesInit) {
        selectedNamespaces = nsSet;
        namespacesInit     = true;
    } else {
        // Keep user's previous selection for existing namespaces; enable newly added ones.
        for (auto const& ns : nsSet) {
            if (selectedNamespaces.empty()) selectedNamespaces.insert(ns);
        }
    }
}

pack::WorkbenchRecipe const* findSelectedRecipe() {
    if (!selectedType) return nullptr;
    for (auto const& tab : classifiedTabs) {
        if (tab.tab.id != *selectedType) continue;
        if (selectedRecipeId) {
            for (auto const* r : tab.recipes) {
                if (r->id == *selectedRecipeId) return r;
            }
        }
        if (!tab.recipes.empty()) return tab.recipes.front();
    }
    return nullptr;
}

void reclassify(pack::GunPackRegistry const& packs, LocalPlayer& player, std::string const& locale) {
    initNamespacesIfNeeded(packs);

    wb::WorkbenchFilterOptions opts;
    opts.tableFilterEnabled = openedTableFilterEnabled;
    opts.allowedNamespaces  = selectedNamespaces;
    opts.searchText         = searchText;
    opts.byHand             = byHandFilter;
    opts.locale             = locale;

    auto const& heldStack = player.getSelectedItem();
    opts.heldItem         = nbt::readItemIdentity(heldStack);
    if (opts.heldItem && opts.heldItem->kind == pack::ItemKind::Gun) {
        auto const* gunTag = heldStack.mUserData.get();
        gun::NbtReader read = [gunTag](auto const& path, auto const& key, int mode) {
            return nbt::readNbt(gunTag, path, key, mode);
        };
        opts.heldGunAdapterAllow = gun::adapter::makeAdapterAllow(read, packs.ruleTags(), packs.adapterRules());
    }

    classifiedTabs   = wb::classifyWorkbenchRecipes(packs, openedBlockId, opts);
    classifiedGen    = packs.generation();
    classifiedLocale = locale;
    needsReclassify  = false;

    // Validate selectedType
    bool typeFound = false;
    if (selectedType) {
        for (auto const& t : classifiedTabs) {
            if (t.tab.id == *selectedType) {
                typeFound = true;
                break;
            }
        }
    }
    if (!typeFound) {
        selectedType = classifiedTabs.empty() ? std::nullopt : std::optional<pack::ResourceId>{classifiedTabs.front().tab.id};
        indexPage    = 0;
    }

    int const maxTypePage = classifiedTabs.empty() ? 0 : static_cast<int>((classifiedTabs.size() - 1) / TabsPerPage);
    typePage              = std::clamp(typePage, 0, maxTypePage);

    // Validate selectedRecipeId & indexPage
    pack::WorkbenchRecipe const* current = findSelectedRecipe();
    if (current) {
        selectedRecipeId = current->id;
        for (auto const& t : classifiedTabs) {
            if (t.tab.id == *selectedType) {
                int const maxIdxPage = t.recipes.empty() ? 0 : static_cast<int>((t.recipes.size() - 1) / RowsPerPage);
                indexPage            = std::clamp(indexPage, 0, maxIdxPage);
                break;
            }
        }
    } else {
        selectedRecipeId.reset();
        indexPage = 0;
    }
    inventorySig.clear(); // force refresh of ingredient counts
}

void refreshMaterialCounts(LocalPlayer& player, pack::WorkbenchRecipe const* recipe) {
    if (!recipe) {
        materialHaveCounts.clear();
        craftMaterialsOk = false;
        inventorySig.clear();
        return;
    }
    auto&     inventory = player.getInventory();
    int const size      = std::min(inventory.getContainerSize(), 36);
    std::string sig     = recipe->id.toString() + "|" + (player.isCreative() ? "C" : "S");
    for (int slot = 0; slot < size; ++slot) {
        auto const& stack = inventory.getItem(slot);
        if (stack.isNull()) continue;
        sig += "|" + std::to_string(slot) + ":" + std::to_string(stack.mCount) + ":" + stack.getTypeName();
    }
    if (sig == inventorySig) return;
    inventorySig = std::move(sig);

    materialHaveCounts.assign(recipe->materials.size(), 0);
    std::vector<wb::InventorySlotSummary> slots;
    slots.reserve(static_cast<size_t>(size));
    for (int slot = 0; slot < size; ++slot) {
        auto const& stack = inventory.getItem(slot);
        slots.push_back({slot, stack.isNull() ? 0 : static_cast<int>(stack.mCount)});
    }

    auto matches = [&](size_t matIdx, size_t slotIdx) -> bool {
        auto const& stack = inventory.getItem(slots[slotIdx].slot);
        if (stack.isNull()) return false;
        return wb::matchesMaterial(
            recipe->materials[matIdx],
            stack.getTypeName(),
            [&](std::string const& tag) {
                ItemTag itemTag{HashedString{tag}};
                return stack.hasTag(itemTag);
            }
        );
    };

    for (size_t m = 0; m < recipe->materials.size(); ++m) {
        int total = 0;
        for (size_t s = 0; s < slots.size(); ++s) {
            if (slots[s].count > 0 && matches(m, s)) total += slots[s].count;
        }
        materialHaveCounts[m] = total;
    }

    if (player.isCreative()) {
        craftMaterialsOk = true;
    } else {
        auto need = [&](size_t m) -> int { return recipe->materials[m].count; };
        craftMaterialsOk = wb::planMaterialDeduction(slots, recipe->materials.size(), matches, need).ok;
    }
}

std::string fitTextWidth(
    std::string                  value,
    float                        maxWidth,
    std::function<float(std::string const&)> const& measure
) {
    if (value.empty() || maxWidth <= 0) return {};
    if (measure(value) <= maxWidth) return value;
    std::string const ellipsis = "...";
    float const       ellW     = measure(ellipsis);
    if (ellW >= maxWidth) return {};
    while (!value.empty()) {
        // Pop one UTF-8 codepoint safely
        while (!value.empty() && (static_cast<unsigned char>(value.back()) & 0xC0u) == 0x80u) value.pop_back();
        if (!value.empty()) value.pop_back();
        if (measure(value + ellipsis) <= maxWidth) return value + ellipsis;
    }
    return {};
}

std::vector<std::string> wrapLines(
    std::string const&                       input,
    float                                    maxWidth,
    std::function<float(std::string const&)> const& measure
) {
    std::vector<std::string> lines;
    if (input.empty()) return lines;
    size_t start = 0;
    while (start <= input.size()) {
        size_t nl = input.find('\n', start);
        std::string_view para = (nl == std::string::npos) ? std::string_view(input).substr(start)
                                                          : std::string_view(input).substr(start, nl - start);
        if (para.empty()) {
            lines.emplace_back();
        } else {
            std::string cur;
            size_t      i = 0;
            while (i < para.size()) {
                // Step one UTF-8 character
                size_t len = 1;
                unsigned char c = static_cast<unsigned char>(para[i]);
                if ((c & 0xE0u) == 0xC0u) len = 2;
                else if ((c & 0xF0u) == 0xE0u) len = 3;
                else if ((c & 0xF8u) == 0xF0u) len = 4;
                len = std::min(len, para.size() - i);
                std::string next = cur;
                next.append(para.data() + i, len);
                if (!cur.empty() && measure(next) > maxWidth) {
                    // Prefer breaking at last ASCII space if available
                    if (auto sp = cur.rfind(' '); sp != std::string::npos && sp > 0) {
                        lines.push_back(cur.substr(0, sp));
                        cur = cur.substr(sp + 1);
                        cur.append(para.data() + i, len);
                    } else {
                        lines.push_back(std::move(cur));
                        cur.assign(para.data() + i, len);
                    }
                } else {
                    cur = std::move(next);
                }
                i += len;
            }
            if (!cur.empty()) lines.push_back(std::move(cur));
        }
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
    return lines;
}

void drawTextScaled(
    MinecraftUIRenderContext& context,
    Font&                     font,
    float                     x,
    float                     y,
    std::string               value,
    mce::Color                color,
    float                     fontScale = 1.f,
    bool                      shadow    = false
) {
    if (value.empty()) return;
    TextMeasureData const  measure{fontScale, 0, shadow, false, false, ::ui::TextAlignment::Left};
    CaretMeasureData const caret{-1, false};
    context.drawText(
        font,
        RectangleArea{x, x + 512.f, y, y + 10.f * fontScale},
        std::move(value),
        color,
        color.a,
        ::ui::TextAlignment::Left,
        measure,
        caret
    );
}

bool decodeMemoryPng(std::string const& bytes, std::vector<uint8_t>& outRgba, int& outW, int& outH) {
    if (bytes.empty() || bytes.size() > static_cast<size_t>(std::numeric_limits<int>::max())) return false;
    int ch = 0;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(
            reinterpret_cast<stbi_uc const*>(bytes.data()),
            static_cast<int>(bytes.size()),
            &outW,
            &outH,
            &ch,
            4
        ),
        stbi_image_free
    );
    if (!pixels || outW <= 0 || outH <= 0) return false;
    outRgba.assign(pixels.get(), pixels.get() + static_cast<size_t>(outW) * static_cast<size_t>(outH) * 4);
    return true;
}

bool decodePackPng(
    pack::GunPackRegistry const& packs,
    std::string const&           assetPath,
    std::vector<uint8_t>&        outRgba,
    int&                         outW,
    int&                         outH
) {
    auto pngBytes = packs.readFile(assetPath, pack::ResourceLookup::Direct);
    return pngBytes && decodeMemoryPng(*pngBytes, outRgba, outW, outH);
}

glm::mat4 boneWorldTransform(model::GeoModel const& geo, int bone) {
    glm::mat4 m(1.f);
    for (int idx : geo.path(bone)) {
        m *= model::partTransform(geo.bones[static_cast<size_t>(idx)]);
    }
    return m;
}

void ensurePreviewModel(pack::GunPackRegistry const& packs, pack::WorkbenchRecipe const* recipe) {
    if (!recipe) {
        previewModelCache = {};
        return;
    }
    if (previewModelCache.recipeId && *previewModelCache.recipeId == recipe->id
        && previewModelCache.generation == packs.generation()) {
        return;
    }

    previewModelCache            = {};
    previewModelCache.recipeId   = recipe->id;
    previewModelCache.generation = packs.generation();

    auto const& res = recipe->result;
    try {
        switch (res.kind) {
        case pack::RecipeResultKind::Gun: {
            auto const* gun     = packs.gun(res.id);
            auto const* display = (gun && gun->index.display) ? packs.gunDisplay(*gun->index.display) : nullptr;
            if (!display || !display->model || !display->texture) break;
            auto geoBytes = packs.readFile(pack::assetPath(*display->model, "geo_models", ".json"), pack::ResourceLookup::Direct);
            if (!geoBytes) break;
            auto                 geo = model::parseGeoModel(pack::parseJsonText(*geoBytes));
            std::vector<uint8_t> rgba;
            int                  tw = 0, th = 0;
            if (!decodePackPng(packs, pack::assetPath(*display->texture, "textures", ".png"), rgba, tw, th)) break;

            gun::InstalledAttachments installed{};
            for (auto const& [slotConst, attId] : res.attachments) {
                for (size_t i = 0; i < gun::AttachmentTypes.size(); ++i) {
                    if (gun::AttachmentTypes[i].constant == slotConst) {
                        installed[i] = attId.toString();
                        break;
                    }
                }
            }
            auto const renderAtts = pack::resolveRenderAttachments(packs, installed);
            model::GunRenderState state;
            state.ammoCount      = res.ammoCount;
            state.bulletInBarrel = res.ammoCount > 0;
            model::applyAttachmentRenderState(state, packs, renderAtts);

            auto gunVerts = model::bake(geo, [&](model::Bone const& bone, model::Bone const* parent) {
                return model::gunVisibility(bone, parent, state);
            });
            if (gunVerts.empty()) break;

            glm::mat4 const fixedMat = model::fixedPlacement(geo, display->transformScale.fixed);
            previewModelCache.layers.push_back(model::workbench::PreviewLayer{
                std::move(gunVerts), std::move(rgba), tw, th, fixedMat
            });

            gun::NbtReader emptyRead = [](auto const&, auto const&, int) -> std::optional<std::string> {
                return std::nullopt;
            };
            auto const gunIdStr = res.id.toString();
            for (size_t slot = 0; slot < renderAtts.size(); ++slot) {
                if (!renderAtts[slot]) continue;
                int const bone = geo.find(std::string(gun::AttachmentTypes[slot].serialized) + "_pos");
                if (bone < 0) continue;
                glm::mat4 const locator = fixedMat * boneWorldTransform(geo, bone);
                std::optional<std::array<float, 3>> mountOffset;

                auto const effective = gun::adapter::effective(
                    gunIdStr,
                    gun::AttachmentTypes[slot].constant,
                    renderAtts[slot]->toString(),
                    emptyRead,
                    packs.ruleTags(),
                    packs.adapterRules()
                );
                if (auto adapterId = effective ? pack::ResourceId::parse(*effective) : std::nullopt;
                    adapterId && packs.slotAdapter(*adapterId)) {
                    try {
                        auto adapter = pack::loadSlotAdapterAssets(packs, *adapterId);
                        mountOffset  = adapter.mountOffset;
                        std::vector<uint8_t> aRgba;
                        int                  aw = 0, ah = 0;
                        auto aVerts = model::bake(adapter.model, model::attachmentVisibility);
                        if (!aVerts.empty() && decodeMemoryPng(adapter.png, aRgba, aw, ah)) {
                            previewModelCache.layers.push_back(model::workbench::PreviewLayer{
                                std::move(aVerts), std::move(aRgba), aw, ah, model::attachmentPlacement(locator)
                            });
                        }
                    } catch (...) {
                    }
                }
                try {
                    auto att = pack::loadAttachmentAssets(packs, *renderAtts[slot]);
                    std::vector<uint8_t> attRgba;
                    int                  attW = 0, attH = 0;
                    auto attVerts = model::bake(att.model, model::attachmentVisibility);
                    if (!attVerts.empty() && decodeMemoryPng(att.png, attRgba, attW, attH)) {
                        previewModelCache.layers.push_back(model::workbench::PreviewLayer{
                            std::move(attVerts),
                            std::move(attRgba),
                            attW,
                            attH,
                            model::attachmentPlacement(locator, mountOffset),
                        });
                    }
                } catch (...) {
                }
            }
            previewModelCache.has3dModel = !previewModelCache.layers.empty();
            break;
        }
        case pack::RecipeResultKind::Attachment: {
            auto att = pack::loadAttachmentAssets(packs, res.id);
            std::vector<uint8_t> rgba;
            int                  w = 0, h = 0;
            auto verts = model::bake(att.model, model::attachmentVisibility);
            if (!verts.empty() && decodeMemoryPng(att.png, rgba, w, h)) {
                previewModelCache.layers.push_back(model::workbench::PreviewLayer{
                    std::move(verts), std::move(rgba), w, h, model::fixedAttachmentPlacement()
                });
                previewModelCache.has3dModel = true;
            }
            break;
        }
        case pack::RecipeResultKind::Ammo: {
            auto ammo = pack::loadAmmoModelAssets(packs, res.id);
            if (!ammo) break;
            std::vector<uint8_t> rgba;
            int                  w = 0, h = 0;
            auto verts = model::bake(ammo->model, [](auto const&, auto const*) { return model::Visit::Draw; });
            if (!verts.empty() && decodeMemoryPng(ammo->png, rgba, w, h)) {
                previewModelCache.layers.push_back(model::workbench::PreviewLayer{
                    std::move(verts), std::move(rgba), w, h, model::fixedPlacement(ammo->model, ammo->fixedScale)
                });
                previewModelCache.has3dModel = true;
            }
            break;
        }
        case pack::RecipeResultKind::Custom: {
            std::string const bedrockId = wb::mapJavaItemToBedrock(res.id.toString());
            if (!wb::isWorkbenchBlockName(bedrockId)) break;
            std::optional<pack::ResourceId> blockId;
            if (res.nbt && res.nbt->is_object()) {
                if (auto it = res.nbt->find("BlockId"); it != res.nbt->end() && it->is_string()) {
                    blockId = pack::ResourceId::parse(it->get<std::string>());
                }
            }
            if (!blockId) blockId = wb::defaultPackBlockIdForBlockName(bedrockId);
            auto const* block   = packs.block(*blockId);
            auto const* display = (block && block->index.display) ? packs.blockDisplay(*block->index.display) : nullptr;
            if (!display) break;
            auto geoBytes = packs.readFile(pack::assetPath(display->model, "geo_models", ".json"), pack::ResourceLookup::Direct);
            if (!geoBytes) break;
            auto geo   = model::parseGeoModel(pack::parseJsonText(*geoBytes));
            auto verts = model::bake(geo, [](auto const&, auto const*) { return model::Visit::Draw; });
            std::vector<uint8_t> rgba;
            int                  w = 0, h = 0;
            if (!verts.empty() && decodePackPng(packs, pack::assetPath(display->texture, "textures", ".png"), rgba, w, h)) {
                auto const fixedTr = model::workbench::resolveDisplayTransform(*display, "fixed");
                previewModelCache.layers.push_back(model::workbench::PreviewLayer{
                    std::move(verts), std::move(rgba), w, h, model::workbench::itemDisplayTransform(fixedTr)
                });
                previewModelCache.has3dModel = true;
            }
            break;
        }
        }
    } catch (...) {
        previewModelCache.layers.clear();
        previewModelCache.has3dModel = false;
    }
}

bool draw3dPreview(
    MinecraftUIRenderContext& context,
    Rect                      clipRect,
    int64_t                   nowMs
) {
    if (!previewModelCache.has3dModel || previewModelCache.layers.empty() || !context.mTextureGroup) return false;
    auto const world = shooter::worldToken();
    if (!world) return false;

    auto& group = *context.mTextureGroup;
    if (previewWorldToken != world || previewTexOwner.lock().get() != &group) {
        clearPreviewTexture();
        previewWorldToken = world;
        previewTexOwner   = context.mTextureGroup;
    }

    int const bucket = static_cast<int>((nowMs % 8000) / 33);
    bool const needRedraw = !previewTexPtr
                         || previewTexRecipeId != previewModelCache.recipeId
                         || previewTexGen != previewModelCache.generation
                         || previewTexScale != previewScale
                         || previewTexAngleBucket != bucket;

    if (needRedraw) {
        float const rotDeg = static_cast<float>(nowMs % 8000) * (360.f / 8000.f);
        auto        bitmap = model::workbench::rasterizeModelPreview(
            previewModelCache.layers,
            static_cast<int>(PreviewTexW),
            static_cast<int>(PreviewTexH),
            static_cast<float>(previewScale) * 2.0f,
            130.f,
            84.f,
            15.f,
            rotDeg
        );
        if (bitmap.rgba.empty()) return false;

        auto makeImage = [&] {
            mce::Image img(PreviewTexW, PreviewTexH, mce::ImageFormat::RGBA8Unorm, mce::ImageUsage::SRGB);
            img.mAlphaUsage = mce::AlphaUsage::Transparent;
            img.setRawImage(mce::Blob(bitmap.rgba.data(), bitmap.rgba.size()));
            return img;
        };

        bool updated = false;
        if (previewTexPtr && previewTexLoc) {
            updated = group.updateTextureInPlace(*previewTexLoc, cg::ImageBuffer(makeImage()));
            if (!updated) {
                group.unloadTexture(*previewTexLoc, false);
                previewTexPtr.reset();
                previewTexLoc.reset();
            }
        }
        if (!updated) {
            auto texName  = fmt::format("tacz/workbench-preview/{}/{}", world, ++previewTexSerial);
            previewTexLoc = std::make_unique<ResourceLocation>(Core::PathView(texName), ResourceFileSystem::Raw);
            auto& uploaded = group.uploadTexture(*previewTexLoc, cg::ImageBuffer(makeImage()));
            previewTexPtr.emplace(uploaded, *previewTexLoc, cg::TextureSetLayerType::Color);
        }
        previewTexRecipeId    = previewModelCache.recipeId;
        previewTexGen         = previewModelCache.generation;
        previewTexScale       = previewScale;
        previewTexAngleBucket = bucket;
    }

    if (!previewTexPtr) return false;
    auto const* data = previewTexPtr->mClientTexture.get();
    if (!data || !data->mClientTexture.get() || data->mIsMissingTexture == IsMissingTexture::Yes) return false;

    context.drawImage(
        *data->mClientTexture,
        {clipRect.x, clipRect.y},
        {clipRect.w, clipRect.h},
        {0.f, 0.f},
        {1.f, 1.f},
        false
    );
    context.flushImages(mce::Color{1.f, 1.f, 1.f, 1.f}, 1.f, HashedString{"ui_textured_and_glcolor"});
    return true;
}

void consumeCraftResults() {
    std::vector<wb::wire::CraftResultMsg> replies;
    {
        std::lock_guard lock(resultInboxMutex);
        replies.swap(resultInbox);
    }
    for (auto const& r : replies) {
        if (craftPending && r.sequence == craftSequence) {
            craftPending = false;
            inventorySig.clear(); // force immediate refresh of material counts
            if (r.success) {
                refit::sounds::click();
            } else if (!r.message.empty()) {
                logger().warn("[workbench] craft rejected: {}", r.message);
            }
        }
    }
    if (craftPending && Clock::now() - craftSentAt > CraftTimeout) {
        craftPending = false;
        inventorySig.clear();
    }
}

void render(ll::event::UIRenderEvent& event) {
    auto&     context = event.uiRenderContext();
    auto&     view    = event.screenView();
    glm::vec2 size    = view.mSize;
    inverseScale      = context.mClient.getGuiData()->mInvGuiScale;
    glm::vec2 pointer = view.mPointerLocationPrevious;

    auto* player = client->getLocalPlayer();
    bool  closeNow = !player || player != openedPlayer || !player->isAlive() || player->isDead() || player->isSpectator();
    if (!closeNow) {
        auto const& p  = player->getPosition();
        double const dx = static_cast<double>(p.x) - (static_cast<double>(openedX) + 0.5);
        double const dy = static_cast<double>(p.y) - (static_cast<double>(openedY) + 0.5);
        double const dz = static_cast<double>(p.z) - (static_cast<double>(openedZ) + 0.5);
        if (dx * dx + dy * dy + dz * dz > wb::MaxInteractDistance * wb::MaxInteractDistance) closeNow = true;
    }
    if (closeNow) {
        if (!closing) {
            closing = true;
            pendingClick.reset();
            pendingWheel.reset();
            modal::scheduleClose(*client, scene.get());
        }
        return;
    }

    auto packs  = TaczMod::getInstance().gunPacksSnapshot();
    auto locale = currentLocale();
    consumeCraftResults();

    if (needsReclassify || classifiedGen != packs->generation() || classifiedLocale != locale) {
        reclassify(*packs, *player, locale);
    }

    pack::WorkbenchRecipe const* selectedRecipe = findSelectedRecipe();
    ensureMaterialCandidates(*packs, selectedRecipe);
    refreshMaterialCounts(*player, selectedRecipe);
    ensurePreviewModel(*packs, selectedRecipe);

    auto fontRepo = context.mClient.getMinecraftGame_DEPRECATED().getFontRepository();
    auto fontPtr  = bitmapFont(*fontRepo);
    if (!fontPtr) return;
    auto& font = *fontPtr;

    float const k       = std::min(1.f, std::min(std::max(100.f, size.x - 24.f) / GuiWidth, std::max(100.f, size.y - 16.f) / GuiHeight));
    float const leftPos = std::floor((size.x - GuiWidth * k) * 0.5f);
    float const topPos  = std::floor((size.y - GuiHeight * k) * 0.5f);
    auto        S       = [&](float ox, float oy, float w, float h) -> Rect {
        return {leftPos + ox * k, topPos + oy * k, w * k, h * k};
    };

    auto const heldIdentity  = nbt::readItemIdentity(player->getSelectedItem());
    bool const emptyByHand   = classifiedTabs.empty() && byHandFilter && heldIdentity.has_value();

    // Locate active tab's recipe list
    wb::ClassifiedTab const* activeTab = nullptr;
    if (selectedType) {
        for (auto const& t : classifiedTabs) {
            if (t.tab.id == *selectedType) {
                activeTab = &t;
                break;
            }
        }
    }

    // Rectangles matching Java GunSmithTableScreen.java 344x186 layout
    Rect const filterBtnRect   = S(-10, 0, 9, 9);
    Rect const leftPanelRect   = S(0, 0, 134, 187);
    Rect const previewClipRect = S(3, 16, 128, 99);
    Rect const scalePlusRect   = S(5, 5, 10, 10);
    Rect const scaleMinusRect  = S(17, 5, 10, 10);
    Rect const scaleResetRect  = S(29, 5, 10, 10);
    Rect const urlBtnRect      = S(112, 164, 18, 18);

    Rect const tabPrevRect     = S(136, 4, 18, 20);
    Rect const tabNextRect     = S(327, 4, 18, 20);
    Rect const listUpRect      = S(143, 56, 96, 6);
    Rect const listDownRect    = S(143, 171, 96, 6);
    Rect const listWheelRect   = S(143, 56, 96, 121);
    Rect const craftBtnRect    = S(289, 162, 48, 18);

    // Filter sidebar geometry
    Rect const searchBoxRect   = S(6, 6, 120, 14);
    Rect const searchClearRect = S(114, 7, 11, 12);
    Rect const byHandRowRect   = S(6, 24, 120, 12);
    Rect const selectAllRect   = S(6, 39, 120, 12);
    Rect const packListRect    = S(4, 54, 126, 128);

    // Empty by-hand clear button geometry
    auto measureNorm = [&](std::string const& s) {
        return static_cast<float>(context.getLineLength(font, s, k, false));
    };
    auto emptyLines = emptyByHand
                        ? wrapLines(tr(*packs, "gui.tacz.gun_smith_table.filter.hand.empty", locale), 184.f * k, measureNorm)
                        : std::vector<std::string>{};
    float const emptyLineH    = 10.f * k;
    float const emptyMsgH     = static_cast<float>(emptyLines.size()) * emptyLineH;
    float const emptyMsgY     = topPos + (187.f * k - emptyMsgH - 28.f * k) * 0.5f;
    Rect const  clearHandRect = {leftPos + 190.f * k, emptyMsgY + emptyMsgH + 10.f * k, 100.f * k, 18.f * k};

    // Handle mouse wheel
    if (auto wheel = std::exchange(pendingWheel, std::nullopt); wheel && !closing) {
        if (filterEnabled && packListRect.contains(wheel->x, wheel->y)) {
            int const maxScroll = std::max(0, static_cast<int>(allNamespaces.size()) - PackRowsMax);
            packScroll = std::clamp(packScroll + (wheel->delta > 0 ? -1 : 1), 0, maxScroll);
        } else if (!emptyByHand && activeTab && !activeTab->recipes.empty() && listWheelRect.contains(wheel->x, wheel->y)) {
            int const maxPage = static_cast<int>((activeTab->recipes.size() - 1) / RowsPerPage);
            indexPage = std::clamp(indexPage + (wheel->delta > 0 ? -1 : 1), 0, maxPage);
        }
    }

    // Handle left click
    if (auto click = std::exchange(pendingClick, std::nullopt); click && !closing) {
        bool handled = false;

        if (filterBtnRect.contains(click->x, click->y)) {
            refit::sounds::click();
            filterEnabled = !filterEnabled;
            searchFocused = filterEnabled;
            handled       = true;
        }

        if (!handled && filterEnabled) {
            if (searchBoxRect.contains(click->x, click->y)) {
                searchFocused = true;
                if (!searchText.empty() && searchClearRect.contains(click->x, click->y)) {
                    refit::sounds::click();
                    searchText.clear();
                    indexPage       = 0;
                    needsReclassify = true;
                }
                handled = true;
            } else {
                searchFocused = false;
                if (byHandRowRect.contains(click->x, click->y)) {
                    refit::sounds::click();
                    byHandFilter    = !byHandFilter;
                    typePage        = 0;
                    indexPage       = 0;
                    needsReclassify = true;
                    handled         = true;
                } else if (selectAllRect.contains(click->x, click->y)) {
                    refit::sounds::click();
                    bool const allSelected = selectedNamespaces.size() == allNamespaces.size();
                    if (allSelected) {
                        selectedNamespaces.clear();
                    } else {
                        selectedNamespaces.insert(allNamespaces.begin(), allNamespaces.end());
                    }
                    typePage        = 0;
                    indexPage       = 0;
                    needsReclassify = true;
                    handled         = true;
                } else if (packListRect.contains(click->x, click->y)) {
                    int const row = static_cast<int>((click->y - packListRect.y) / (14.f * k));
                    int const idx = packScroll + row;
                    if (row >= 0 && row < PackRowsMax && idx >= 0 && idx < static_cast<int>(allNamespaces.size())) {
                        refit::sounds::click();
                        auto const& ns = allNamespaces[static_cast<size_t>(idx)];
                        if (selectedNamespaces.contains(ns)) selectedNamespaces.erase(ns);
                        else selectedNamespaces.insert(ns);
                        typePage        = 0;
                        indexPage       = 0;
                        needsReclassify = true;
                        handled         = true;
                    }
                }
            }
        }

        if (!handled && !filterEnabled) {
            if (scalePlusRect.contains(click->x, click->y)) {
                refit::sounds::click();
                previewScale = std::min(previewScale + 20, 200);
                handled      = true;
            } else if (scaleMinusRect.contains(click->x, click->y)) {
                refit::sounds::click();
                previewScale = std::max(previewScale - 20, 10);
                handled      = true;
            } else if (scaleResetRect.contains(click->x, click->y)) {
                refit::sounds::click();
                previewScale = 70;
                handled      = true;
            } else if (urlBtnRect.contains(click->x, click->y)) {
                refit::sounds::click();
                handled = true;
            }
        }

        if (!handled && emptyByHand && clearHandRect.contains(click->x, click->y)) {
            refit::sounds::click();
            byHandFilter    = false;
            typePage        = 0;
            indexPage       = 0;
            needsReclassify = true;
            handled         = true;
        }

        if (!handled && !emptyByHand && !classifiedTabs.empty()) {
            int const maxTypePage = static_cast<int>((classifiedTabs.size() - 1) / TabsPerPage);
            if (tabPrevRect.contains(click->x, click->y)) {
                refit::sounds::click();
                if (typePage > 0) --typePage;
                handled = true;
            } else if (tabNextRect.contains(click->x, click->y)) {
                refit::sounds::click();
                if (typePage < maxTypePage) ++typePage;
                handled = true;
            }
            for (int i = 0; !handled && i < TabsPerPage; ++i) {
                int const tIdx = typePage * TabsPerPage + i;
                if (tIdx >= static_cast<int>(classifiedTabs.size())) break;
                Rect const tabR = S(157.f + 24.f * i, 2.f, 24.f, 25.f);
                if (tabR.contains(click->x, click->y)) {
                    refit::sounds::click();
                    selectedType = classifiedTabs[static_cast<size_t>(tIdx)].tab.id;
                    indexPage    = 0;
                    auto const& recs = classifiedTabs[static_cast<size_t>(tIdx)].recipes;
                    selectedRecipeId = recs.empty() ? std::nullopt : std::optional<pack::ResourceId>{recs.front()->id};
                    inventorySig.clear();
                    handled = true;
                }
            }
        }

        if (!handled && !emptyByHand && activeTab && !activeTab->recipes.empty()) {
            int const maxIdxPage = static_cast<int>((activeTab->recipes.size() - 1) / RowsPerPage);
            if (listUpRect.contains(click->x, click->y)) {
                refit::sounds::click();
                if (indexPage > 0) --indexPage;
                handled = true;
            } else if (listDownRect.contains(click->x, click->y)) {
                refit::sounds::click();
                if (indexPage < maxIdxPage) ++indexPage;
                handled = true;
            }
            for (int i = 0; !handled && i < RowsPerPage; ++i) {
                int const rIdx = indexPage * RowsPerPage + i;
                if (rIdx >= static_cast<int>(activeTab->recipes.size())) break;
                Rect const rowR = S(144.f, 66.f + 17.f * i, 94.f, 16.f);
                if (rowR.contains(click->x, click->y)) {
                    refit::sounds::click();
                    selectedRecipeId = activeTab->recipes[static_cast<size_t>(rIdx)]->id;
                    inventorySig.clear();
                    handled = true;
                }
            }
        }

        if (!handled && !emptyByHand && selectedRecipe && craftBtnRect.contains(click->x, click->y)) {
            refit::sounds::click();
            if (!craftPending && (player->isCreative() || craftMaterialsOk)
                && net::WorkbenchCraftRequestPacket::canSendToServer()) {
                ++craftSequence;
                craftPending = true;
                craftSentAt  = Clock::now();
                net::WorkbenchCraftRequestPacket{
                    wb::wire::CraftRequestMsg{selectedRecipe->id.toString(), craftSequence}
                }.sendToServer();
            }
            handled = true;
        }

        if (needsReclassify) {
            reclassify(*packs, *player, locale);
            activeTab = nullptr;
            if (selectedType) {
                for (auto const& t : classifiedTabs) {
                    if (t.tab.id == *selectedType) {
                        activeTab = &t;
                        break;
                    }
                }
            }
        }
        selectedRecipe = findSelectedRecipe();
        ensureMaterialCandidates(*packs, selectedRecipe);
        refreshMaterialCounts(*player, selectedRecipe);
        ensurePreviewModel(*packs, selectedRecipe);
    }

    // Recompute emptyByHand after any click-triggered reclassify
    bool const showEmptyByHand = classifiedTabs.empty() && byHandFilter && heldIdentity.has_value();

    mce::Color const White{1.f, 1.f, 1.f, 1.f};
    mce::Color const Black{0.f, 0.f, 0.f, 1.f};
    mce::Color const DarkGray = colorHex(0x555555);
    mce::Color const Red      = colorHex(0xFF0000);
    mce::Color const Muted    = colorHex(0x888888);

    // 1. Dimmed screen backdrop
    fillRect(context, {0, 0, size.x, size.y}, Black, 0.5f);
    context.flushImages(White, 1.f, HashedString{"ui_fillColor"});

    // 2. Main background panels
    drawSprite(context, SideTexture, leftPanelRect, 0, 0, 134, 187);
    if (showEmptyByHand) {
        fillRect(context, S(136, 0, 208, 187), colorHex(0xC6C6C6), 1.f);
        drawBorder(context, S(136, 0, 208, 187), 2.f * k, colorHex(0x555555), 1.f);
        context.flushImages(White, 1.f, HashedString{"ui_fillColor"});
    } else {
        drawSprite(context, MainTexture, S(136, 27, 208, 160), 0, 0, 208, 160);
    }

    // 3. F filter button
    fillRect(context, filterBtnRect, colorHex(0x222222), 0.72f);
    if (filterBtnRect.contains(pointer.x, pointer.y) || filterEnabled) {
        drawBorder(context, filterBtnRect, 1.f * k, colorHex(0xF3EFE0), 1.f);
    }
    context.flushImages(White, 1.f, HashedString{"ui_fillColor"});

    // Deferred item renders (drawn via BaseActorRenderContext AFTER background textures flush)
    struct GuiItemDrawOp {
        ItemStack const* stack = nullptr;
        float            x = 0, y = 0, scale = 1.f;
    };
    std::vector<GuiItemDrawOp> guiItems;

    // 4. Left panel sprites (either preview zoom buttons + icon, or filter sidebar)
    if (!filterEnabled) {
        drawSprite(context, MainTexture, scalePlusRect, 188, scalePlusRect.contains(pointer.x, pointer.y) ? 183.f : 173.f, 10, 10);
        drawSprite(context, MainTexture, scaleMinusRect, 200, scaleMinusRect.contains(pointer.x, pointer.y) ? 183.f : 173.f, 10, 10);
        drawSprite(context, MainTexture, scaleResetRect, 212, scaleResetRect.contains(pointer.x, pointer.y) ? 183.f : 173.f, 10, 10);
        drawSprite(context, MainTexture, urlBtnRect, 149, urlBtnRect.contains(pointer.x, pointer.y) ? 229.f : 211.f, 18, 18);
    }

    // 5. Right panel chrome: tabs, page arrows, recipe rows, craft button
    std::optional<std::string> hoverTabTip;
    pack::WorkbenchRecipe const* hoverRecipe = nullptr;

    if (!showEmptyByHand) {
        if (!classifiedTabs.empty()) {
            bool const prevHov = tabPrevRect.contains(pointer.x, pointer.y);
            bool const nextHov = tabNextRect.contains(pointer.x, pointer.y);
            drawSprite(context, MainTexture, tabPrevRect, 0, prevHov ? 182.f : 162.f, 18, 20);
            drawSprite(context, MainTexture, tabNextRect, 20, nextHov ? 182.f : 162.f, 18, 20);

            for (int i = 0; i < TabsPerPage; ++i) {
                int const tIdx = typePage * TabsPerPage + i;
                if (tIdx >= static_cast<int>(classifiedTabs.size())) break;
                auto const& tabEntry = classifiedTabs[static_cast<size_t>(tIdx)];
                Rect const  tabR     = S(157.f + 24.f * i, 2.f, 24.f, 25.f);
                bool const  isSel    = selectedType && tabEntry.tab.id == *selectedType;
                bool const  isHov    = tabR.contains(pointer.x, pointer.y);
                drawSprite(context, MainTexture, tabR, isSel ? 0.f : 26.f, isHov ? 229.f : 204.f, 24, 25);
                if (isHov) hoverTabTip = tr(*packs, tabEntry.tab.name, locale);

                Rect const iconR = {tabR.x + 4.f * k, tabR.y + 5.f * k, 16.f * k, 16.f * k};
                std::optional<std::string> iconPath;
                if (tabEntry.tab.icon.identity) iconPath = pack::itemIcon(*packs, *tabEntry.tab.icon.identity);
                if (iconPath) {
                    drawPackIconFitted(context, *packs, *iconPath, iconR);
                } else if (auto const* st = resolveCustomIconStack(tabEntry.tab.icon.item)) {
                    guiItems.push_back({st, iconR.x, iconR.y, k});
                }
            }
        }

        if (activeTab && !activeTab->recipes.empty()) {
            drawSprite(context, MainTexture, listUpRect, 40, listUpRect.contains(pointer.x, pointer.y) ? 172.f : 166.f, 96, 6);
            drawSprite(context, MainTexture, listDownRect, 40, listDownRect.contains(pointer.x, pointer.y) ? 192.f : 186.f, 96, 6);

            for (int i = 0; i < RowsPerPage; ++i) {
                int const rIdx = indexPage * RowsPerPage + i;
                if (rIdx >= static_cast<int>(activeTab->recipes.size())) break;
                auto const* rec   = activeTab->recipes[static_cast<size_t>(rIdx)];
                Rect const  rowR  = S(144.f, 66.f + 17.f * i, 94.f, 16.f);
                bool const  isSel = selectedRecipe && rec->id == selectedRecipe->id;
                bool const  isHov = rowR.contains(pointer.x, pointer.y);
                if (isHov) hoverRecipe = rec;
                if (isSel) {
                    if (isHov) drawSprite(context, MainTexture, {rowR.x - k, rowR.y - k, rowR.w + 2.f * k, rowR.h + 2.f * k}, 52, 229, 96, 18);
                    else drawSprite(context, MainTexture, rowR, 53, 230, 94, 16);
                } else {
                    if (isHov) drawSprite(context, MainTexture, {rowR.x - k, rowR.y - k, rowR.w + 2.f * k, rowR.h + 2.f * k}, 52, 211, 96, 18);
                    else drawSprite(context, MainTexture, rowR, 53, 212, 94, 16);
                }

                Rect const iconR = {rowR.x + 1.f * k, rowR.y, 16.f * k, 16.f * k};
                if (auto path = wb::recipeResultIcon(*packs, rec->result)) {
                    drawPackIconFitted(context, *packs, *path, iconR);
                } else if (auto const* st = resolveCustomIconStack(rec->result.id.toString())) {
                    guiItems.push_back({st, iconR.x, iconR.y, k});
                }
            }
        }

        // Craft button sprite
        bool const hasRec  = selectedRecipe != nullptr;
        bool const canAct  = hasRec && !craftPending && (player->isCreative() || craftMaterialsOk);
        bool const craftHv = hasRec && craftBtnRect.contains(pointer.x, pointer.y);
        drawSprite(context, MainTexture, craftBtnRect, 138, (hasRec && craftHv) ? 182.f : 164.f, 48, 18, canAct ? 1.f : 0.7f);
    } else {
        // Clear held filter button
        fillRect(context, clearHandRect, colorHex(0x222222), 0.75f);
        if (clearHandRect.contains(pointer.x, pointer.y)) drawBorder(context, clearHandRect, 1.f * k, colorHex(0xF3EFE0), 1.f);
        context.flushImages(White, 1.f, HashedString{"ui_fillColor"});
    }

    // 6. Clipped rotating 3D preview on left panel (when !filterEnabled), falling back to 2D icon when no 3D model exists
    auto const nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
    if (!filterEnabled && selectedRecipe) {
        context.saveCurrentClippingRectangle();
        context.setClippingRectangle(RectangleArea{
            previewClipRect.x,
            previewClipRect.x + previewClipRect.w,
            previewClipRect.y,
            previewClipRect.y + previewClipRect.h,
        });
        if (!draw3dPreview(context, previewClipRect, nowMs)) {
            float const zoomFactor = static_cast<float>(previewScale) / 70.f;
            float const baseW      = 106.f * k * zoomFactor;
            float const baseH      = 78.f * k * zoomFactor;
            Rect const  drawBox    = {
                previewClipRect.x + (previewClipRect.w - baseW) * 0.5f,
                previewClipRect.y + (previewClipRect.h - baseH) * 0.5f,
                baseW,
                baseH,
            };
            if (auto path = wb::recipeResultIcon(*packs, selectedRecipe->result)) {
                drawPackIconFitted(context, *packs, *path, drawBox);
            } else if (auto const* st = resolveCustomIconStack(selectedRecipe->result.id.toString())) {
                float const maxScale  = std::min(previewClipRect.w, previewClipRect.h) / 16.f;
                float const itemScale = std::clamp(3.f * k * zoomFactor, 0.5f, maxScale);
                float const itemSz    = 16.f * itemScale;
                guiItems.push_back({
                    st,
                    previewClipRect.x + (previewClipRect.w - itemSz) * 0.5f,
                    previewClipRect.y + (previewClipRect.h - itemSz) * 0.5f,
                    itemScale,
                });
            }
        }
        context.restoreSavedClippingRectangle();
    }

    // 7. Filter sidebar fills (when filterEnabled)
    if (filterEnabled) {
        fillRect(context, leftPanelRect, Black, 0.55f);
        fillRect(context, searchBoxRect, colorHex(0x181818), 0.92f);
        drawBorder(context, searchBoxRect, 1.f * k, colorHex(searchFocused ? 0xFFFFFF : 0x888888), 1.f);

        auto drawCheckbox = [&](Rect rowR, bool checked) {
            Rect const box = {rowR.x, rowR.y + 1.f * k, 10.f * k, 10.f * k};
            fillRect(context, box, colorHex(0x1E1E1E), 0.95f);
            drawBorder(context, box, 1.f * k, colorHex(rowR.contains(pointer.x, pointer.y) ? 0xFFFFFF : 0xAAAAAA), 1.f);
            if (checked) {
                fillRect(context, {box.x + 2.f * k, box.y + 2.f * k, 6.f * k, 6.f * k}, colorHex(0x55FF55), 1.f);
            }
        };
        drawCheckbox(byHandRowRect, byHandFilter);
        drawCheckbox(selectAllRect, !allNamespaces.empty() && selectedNamespaces.size() == allNamespaces.size());
        for (int row = 0; row < PackRowsMax; ++row) {
            int const idx = packScroll + row;
            if (idx >= static_cast<int>(allNamespaces.size())) break;
            Rect const r = {leftPos + 6.f * k, packListRect.y + row * 14.f * k, 120.f * k, 12.f * k};
            drawCheckbox(r, selectedNamespaces.contains(allNamespaces[static_cast<size_t>(idx)]));
        }
        context.flushImages(White, 1.f, HashedString{"ui_fillColor"});
    }

    // 8. 6x2 Material Grid item collection & hover detection
    std::vector<std::string> hoverMaterialTip;
    if (!showEmptyByHand && selectedRecipe) {
        size_t const matCount = std::min<size_t>(selectedRecipe->materials.size(), 12);
        for (size_t idx = 0; idx < matCount; ++idx) {
            int const  row  = static_cast<int>(idx / 2);
            int const  col  = static_cast<int>(idx % 2);
            Rect const cell = S(254.f + 45.f * col, 62.f + 17.f * row, 16.f, 16.f);

            ItemStack const* chosen = nullptr;
            if (idx < materialCandidates.size() && !materialCandidates[idx].stacks.empty()) {
                auto const& cands = materialCandidates[idx].stacks;
                size_t const ci   = static_cast<size_t>((nowMs / 1000) % static_cast<int64_t>(cands.size()));
                chosen            = &cands[ci];
                guiItems.push_back({chosen, cell.x, cell.y, k});
            } else {
                fillRect(context, cell, colorHex(0x3A3A3A), 0.85f);
                context.flushImages(White, 1.f, HashedString{"ui_fillColor"});
            }

            if (cell.contains(pointer.x, pointer.y)) {
                if (chosen) {
                    hoverMaterialTip.push_back(chosen->getHoverName());
                } else if (idx < materialCandidates.size() && !materialCandidates[idx].fallbackLabel.empty()) {
                    hoverMaterialTip.push_back(materialCandidates[idx].fallbackLabel);
                }
                if (!selectedRecipe->materials[idx].options.empty() && selectedRecipe->materials[idx].options.front().isTag) {
                    hoverMaterialTip.push_back("§7#" + selectedRecipe->materials[idx].options.front().id);
                }
            }
        }
    }

    // 9. Render all native/TaCZ item icons through MCAPI ItemRenderer::renderGuiItemNew
    if (!guiItems.empty()) {
        BaseActorRenderContext barc(
            context.mScreenContext,
            context.mClient,
            context.mClient.getMinecraftGame_DEPRECATED()
        );
        for (auto const& op : guiItems) {
            if (!op.stack || op.stack->isNull()) continue;
            barc.mItemRenderer.renderGuiItemNew(barc, *op.stack, 0, op.x, op.y, false, 1.f, 1.f, op.scale, 0);
        }
    }

    // 10. All text labels (drawn on top of panels and icons)
    // "F" label
    {
        float const fw = static_cast<float>(context.getLineLength(font, "F", k, false));
        drawTextScaled(context, font, filterBtnRect.x + (filterBtnRect.w - fw) * 0.5f, filterBtnRect.y + 0.5f * k, "F", colorHex(0xF3EFE0), k, false);
    }

    std::vector<Rect> underlineRects;
    if (!filterEnabled) {
        std::string previewLabel = tr(*packs, "gui.tacz.gun_smith_table.preview", locale);
        float const pw = static_cast<float>(context.getLineLength(font, previewLabel, k, false));
        drawTextScaled(context, font, leftPos + 108.f * k - pw * 0.5f, topPos + 5.f * k, std::move(previewLabel), DarkGray, k, false);

        if (selectedRecipe) {
            // PackInfo metadata on lower-left panel (strictly DarkGray with drawn underline bars)
            std::string const ns = selectedRecipe->result.id.ns.empty() ? selectedRecipe->id.ns : selectedRecipe->result.id.ns;
            if (auto const* info = packs->packInfo(ns)) {
                float const nameScale = 0.75f * k;
                float const subScale  = 0.5f * k;
                std::string packName  = pack::stripFormatting(tr(*packs, info->name, locale));
                float const nameW     = static_cast<float>(context.getLineLength(font, packName, nameScale, false));
                drawTextScaled(context, font, leftPos + 6.f * k, topPos + 122.f * k, packName, DarkGray, nameScale, false);

                if (!info->version.empty()) {
                    std::string const verText = "v" + pack::stripFormatting(info->version);
                    float const       verX    = leftPos + 6.f * k + nameW + 3.f * k;
                    float const       verY    = topPos + 123.f * k;
                    float const       verW    = static_cast<float>(context.getLineLength(font, verText, subScale, false));
                    drawTextScaled(context, font, verX, verY, verText, DarkGray, subScale, false);
                    underlineRects.push_back({verX, verY + 8.5f * subScale, verW, std::max(1.f, 0.5f * k)});
                }

                float curY           = topPos + 130.f * k;
                float const maxInfoY = topPos + 181.f * k;
                auto measureSub      = [&](std::string const& s) {
                    return static_cast<float>(context.getLineLength(font, s, subScale, false));
                };
                if (!info->desc.empty()) {
                    auto descLines = wrapLines(pack::stripFormatting(tr(*packs, info->desc, locale)), 122.f * k, measureSub);
                    for (auto& line : descLines) {
                        if (curY > maxInfoY - 18.f * k) break;
                        drawTextScaled(context, font, leftPos + 6.f * k, curY, std::move(line), DarkGray, subScale, false);
                        curY += 5.5f * k;
                    }
                    curY += 2.f * k;
                }
                auto putSegmentedMetaLine = [&](std::string const& prefixRaw, std::string const& valueRaw) {
                    if (curY > maxInfoY) return;
                    auto segs        = model::workbench::parseUnderlinedSegments(prefixRaw);
                    auto const clean = pack::stripFormatting(valueRaw);
                    if (!clean.empty()) {
                        if (!segs.empty() && !segs.back().underlined) segs.back().text += clean;
                        else segs.push_back({clean, false});
                    }
                    float const startX = leftPos + 6.f * k;
                    float const maxX   = startX + 122.f * k;
                    float       x      = startX;
                    for (auto const& seg : segs) {
                        float const avail = maxX - x;
                        if (avail <= 0.f) break;
                        std::string const fitted = fitTextWidth(seg.text, avail, measureSub);
                        if (!fitted.empty()) {
                            float const sw = measureSub(fitted);
                            drawTextScaled(context, font, x, curY, fitted, DarkGray, subScale, false);
                            if (seg.underlined) {
                                underlineRects.push_back({x, curY + 8.5f * subScale, sw, std::max(1.f, 0.5f * k)});
                            }
                            x += sw;
                        }
                        if (fitted.size() < seg.text.size()) break;
                    }
                    curY += 6.f * k;
                };
                if (!info->license.empty()) {
                    putSegmentedMetaLine(tr(*packs, "gui.tacz.gun_smith_table.license", locale), info->license);
                }
                if (!info->authors.empty()) {
                    std::string joined;
                    for (size_t a = 0; a < info->authors.size(); ++a) {
                        if (a) joined += ", ";
                        joined += info->authors[a];
                    }
                    putSegmentedMetaLine(tr(*packs, "gui.tacz.gun_smith_table.authors", locale), joined);
                }
                if (!info->date.empty()) {
                    putSegmentedMetaLine(tr(*packs, "gui.tacz.gun_smith_table.date", locale), info->date);
                }
            }
        }
    } else {
        // Filter sidebar text
        float const smallScale = 0.8f * k;
        auto measureSmall = [&](std::string const& s) {
            return static_cast<float>(context.getLineLength(font, s, smallScale, false));
        };
        if (searchText.empty()) {
            std::string hint = tr(*packs, "gui.tacz.gun_smith_table.filter.search", locale);
            if (searchFocused && ((nowMs / 500) % 2 == 0)) hint = "|";
            drawTextScaled(context, font, searchBoxRect.x + 3.f * k, searchBoxRect.y + 3.f * k, std::move(hint), Muted, smallScale, false);
        } else {
            std::string shown = searchText + ((searchFocused && ((nowMs / 500) % 2 == 0)) ? "_" : "");
            drawTextScaled(context, font, searchBoxRect.x + 3.f * k, searchBoxRect.y + 3.f * k, fitTextWidth(shown, 102.f * k, measureSmall), White, smallScale, false);
            drawTextScaled(context, font, searchClearRect.x + 3.f * k, searchClearRect.y + 2.f * k, "x", colorHex(0xFF7777), smallScale, false);
        }
        drawTextScaled(context, font, byHandRowRect.x + 14.f * k, byHandRowRect.y + 2.f * k,
            fitTextWidth(tr(*packs, "gui.tacz.gun_smith_table.filter.handgun", locale), 104.f * k, measureSmall), White, smallScale, true);
        drawTextScaled(context, font, selectAllRect.x + 14.f * k, selectAllRect.y + 2.f * k,
            fitTextWidth(tr(*packs, "gui.tacz.gun_smith_table.filter.all", locale), 104.f * k, measureSmall), White, smallScale, true);
        for (int row = 0; row < PackRowsMax; ++row) {
            int const idx = packScroll + row;
            if (idx >= static_cast<int>(allNamespaces.size())) break;
            auto const& ns    = allNamespaces[static_cast<size_t>(idx)];
            auto const* info  = packs->packInfo(ns);
            std::string label = info && !info->name.empty() ? tr(*packs, info->name, locale) : ns;
            drawTextScaled(context, font, leftPos + 20.f * k, packListRect.y + row * 14.f * k + 2.f * k,
                fitTextWidth(std::move(label), 104.f * k, measureSmall), White, smallScale, true);
        }
    }

    if (showEmptyByHand) {
        float y = emptyMsgY;
        for (auto const& line : emptyLines) {
            float const w = static_cast<float>(context.getLineLength(font, line, k, false));
            drawTextScaled(context, font, leftPos + 240.f * k - w * 0.5f, y, line, colorHex(0x444444), k, false);
            y += emptyLineH;
        }
        std::string clearTxt = tr(*packs, "gui.tacz.gun_smith_table.filter.hand.clear", locale);
        float const cw = static_cast<float>(context.getLineLength(font, clearTxt, k, false));
        drawTextScaled(context, font, clearHandRect.x + (clearHandRect.w - cw) * 0.5f, clearHandRect.y + 5.f * k, std::move(clearTxt), colorHex(0xF3EFE0), k, false);
    } else {
        if (activeTab) {
            drawTextScaled(context, font, leftPos + 150.f * k, topPos + 32.f * k, tr(*packs, activeTab->tab.name, locale), DarkGray, k, false);
            for (int i = 0; i < RowsPerPage; ++i) {
                int const rIdx = indexPage * RowsPerPage + i;
                if (rIdx >= static_cast<int>(activeTab->recipes.size())) break;
                auto const* rec  = activeTab->recipes[static_cast<size_t>(rIdx)];
                Rect const  rowR = S(144.f, 66.f + 17.f * i, 94.f, 16.f);
                std::string name = wb::recipeResultDisplayName(*packs, rec->result, locale);
                name             = fitTextWidth(std::move(name), 72.f * k, measureNorm);
                float const nw   = measureNorm(name);
                drawTextScaled(context, font, rowR.x + 20.f * k + std::max(0.f, (72.f * k - nw) * 0.5f), rowR.y + 4.f * k, std::move(name), White, k, true);
            }
        }

        drawTextScaled(context, font, leftPos + 254.f * k, topPos + 50.f * k, tr(*packs, "gui.tacz.gun_smith_table.ingredient", locale), DarkGray, k, false);

        std::string craftLabel = tr(*packs, "gui.tacz.gun_smith_table.craft", locale);
        float const clw        = static_cast<float>(context.getLineLength(font, craftLabel, k, false));
        drawTextScaled(context, font, leftPos + 312.f * k - clw * 0.5f, topPos + 167.f * k, std::move(craftLabel),
            selectedRecipe ? White : Muted, k, false);

        if (selectedRecipe) {
            if (!filterEnabled) {
                std::string countText = formatIntPlaceholder(tr(*packs, "gui.tacz.gun_smith_table.count", locale), selectedRecipe->result.count);
                drawTextScaled(context, font, leftPos + 254.f * k, topPos + 140.f * k, std::move(countText), DarkGray, k, false);
            }
            // Half-scale need/have counts for 6x2 material grid
            float const countScale = 0.5f * k;
            size_t const matCount  = std::min<size_t>(selectedRecipe->materials.size(), 12);
            for (size_t idx = 0; idx < matCount; ++idx) {
                int const   row  = static_cast<int>(idx / 2);
                int const   col  = static_cast<int>(idx % 2);
                float const tx   = leftPos + (254.f + 45.f * col + 17.f) * k;
                float const ty   = topPos + (62.f + 17.f * row + 10.f) * k;
                int const   need = selectedRecipe->materials[idx].count;
                if (player->isCreative()) {
                    drawTextScaled(context, font, tx, ty, std::to_string(need) + "/\xE2\x88\x9E", White, countScale, false);
                } else {
                    int const have = idx < materialHaveCounts.size() ? materialHaveCounts[idx] : 0;
                    drawTextScaled(context, font, tx, ty, std::to_string(need) + "/" + std::to_string(have),
                        have >= need ? White : Red, countScale, false);
                }
            }
        }
    }

    if (!underlineRects.empty()) {
        for (auto const& r : underlineRects) fillRect(context, r, DarkGray, 1.f);
        context.flushImages(White, 1.f, HashedString{"ui_fillColor"});
    }
    context.flushText(0, std::nullopt);

    // 11. Hover tooltips (drawn last, on top of everything)
    if (filterBtnRect.contains(pointer.x, pointer.y)) {
        std::vector<std::string> tip{tr(*packs, "gui.tacz.gun_smith_table.filter", locale)};
        hud::drawTooltip(context, font, tip, pointer.x, pointer.y, size.x, size.y, 1.f, {}, false, hud::TooltipSurface::Refit);
    } else if (!filterEnabled && selectedRecipe && urlBtnRect.contains(pointer.x, pointer.y)) {
        std::string const ns = selectedRecipe->result.id.ns.empty() ? selectedRecipe->id.ns : selectedRecipe->result.id.ns;
        if (auto const* info = packs->packInfo(ns); info && !info->url.empty()) {
            std::vector<std::string> tip{info->url};
            hud::drawTooltip(context, font, tip, pointer.x, pointer.y, size.x, size.y, 1.f, {}, false, hud::TooltipSurface::Refit);
        }
    } else if (hoverTabTip) {
        std::vector<std::string> tip{*hoverTabTip};
        hud::drawTooltip(context, font, tip, pointer.x, pointer.y, size.x, size.y, 1.f, {}, false, hud::TooltipSurface::Refit);
    } else if (!hoverMaterialTip.empty()) {
        hud::drawTooltip(context, font, hoverMaterialTip, pointer.x, pointer.y, size.x, size.y, 1.f, {}, false, hud::TooltipSurface::Refit);
    } else if (hoverRecipe) {
        if (hoverRecipe->result.kind == pack::RecipeResultKind::Attachment) {
            static uint64_t                     cachedGen = 0;
            static pack::ResourceId             cachedId;
            static std::string                  cachedLocale;
            static pack::AttachmentRichTooltip  cachedAttTip;
            auto const                          gen = packs->generation();
            if (cachedGen != gen || cachedId != hoverRecipe->result.id || cachedLocale != locale) {
                cachedAttTip = pack::buildAttachmentTooltip(*packs, hoverRecipe->result.id, locale);
                cachedGen    = gen;
                cachedId     = hoverRecipe->result.id;
                cachedLocale = locale;
            }
            hud::drawAttachmentTooltip(context, font, cachedAttTip, pointer.x, pointer.y, size.x, size.y, 1.f,
                hoverRecipe->result.id.toString(), shooter::tooltipShiftHeld(), hud::TooltipSurface::Refit);
        } else if (auto ident = wb::recipeResultIdentity(hoverRecipe->result)) {
            pack::TooltipState state;
            if (ident->kind == pack::ItemKind::Gun) {
                if (auto const* gun = packs->gun(ident->id)) {
                    state.ammo    = std::max(0, hoverRecipe->result.ammoCount);
                    state.chamber = false;
                    state.mode    = gun->data.fireModes.empty() ? std::nullopt : gun->data.fireModes.front();
                }
            }
            auto tip = pack::buildItemTooltip(*packs, *ident, locale, state);
            hud::drawTooltip(context, font, tip.lines, pointer.x, pointer.y, size.x, size.y, 1.f,
                ident->id.toString(), false, hud::TooltipSurface::Refit);
        } else if (auto const* st = resolveCustomIconStack(hoverRecipe->result.id.toString())) {
            std::vector<std::string> tip{st->getHoverName()};
            hud::drawTooltip(context, font, tip, pointer.x, pointer.y, size.x, size.y, 1.f, {}, false, hud::TooltipSurface::Refit);
        }
    }
}

void onModalPopped() {
    std::lock_guard lock(mutex);
    if (!scene) return;
    logger().info("[workbench] closed block={}", openedBlockId.toString());
    clearState();
}

void openScreen(wb::wire::OpenMsg const& msg) {
    auto ci = ll::service::getClientInstance();
    if (!ci || !shooter::ownsClient(&*ci)) return;
    auto* player = ci->getLocalPlayer();
    if (!player || !player->isAlive() || player->isDead() || player->isSpectator()) return;
    if (!ci->getScreenName().starts_with("hud_screen")) return;

    std::lock_guard lock(mutex);
    if (!modal::ready() || scene || modal::isOpen()) return;

    clearState();
    client        = &*ci;
    openedPlayer  = player;
    openedBlockId = pack::ResourceId::parse(msg.blockId).value_or(pack::ResourceId{"tacz", "gun_smith_table"});
    openedX                  = msg.x;
    openedY                  = msg.y;
    openedZ                  = msg.z;
    openedTableFilterEnabled = msg.tableFilterEnabled;
    accepting                = true;
    needsReclassify = true;

    scene = modal::open(*ci, {onModalPopped});
    if (!scene) {
        logger().warn("[workbench] modal::open returned null");
        clearState();
        return;
    }
    logger().info("[workbench] opened block={} pos=({},{},{})", openedBlockId.toString(), openedX, openedY, openedZ);
}

std::optional<char> mapSearchKey(int keyCode, bool shift) {
    if (keyCode >= 'A' && keyCode <= 'Z') {
        return static_cast<char>(shift ? keyCode : (keyCode - 'A' + 'a'));
    }
    if (keyCode >= '0' && keyCode <= '9') {
        return static_cast<char>(keyCode);
    }
    if (keyCode == VK_SPACE) return ' ';
    if (keyCode == VK_OEM_MINUS) return shift ? '_' : '-';
    if (keyCode == VK_OEM_PERIOD) return '.';
    if (keyCode == VK_OEM_1) return shift ? ':' : ';';
    if (keyCode == VK_OEM_2) return '/';
    return std::nullopt;
}

class WorkbenchOpenHandler final : public ll::network::PacketHandlerBase<WorkbenchOpenHandler, net::WorkbenchOpenPacket> {
public:
    void handlePacket(
        NetworkIdentifier const&,
        NetEventCallback&,
        ll::network::PacketSide,
        net::WorkbenchOpenPacket const& packet
    ) const {
        if (!packet.message) return;
        auto msg = *packet.message;
        ll::thread::ClientThreadExecutor::getDefault().execute([msg = std::move(msg)] {
            if (!shooter::worldToken()) return;
            openScreen(msg);
        });
    }
};

class WorkbenchCraftResultHandler final
: public ll::network::PacketHandlerBase<WorkbenchCraftResultHandler, net::WorkbenchCraftResultPacket> {
public:
    void handlePacket(
        NetworkIdentifier const&,
        NetEventCallback&,
        ll::network::PacketSide,
        net::WorkbenchCraftResultPacket const& packet
    ) const {
        if (!accepting || !packet.result) return;
        std::lock_guard lock(resultInboxMutex);
        if (resultInbox.size() < 16) resultInbox.push_back(*packet.result);
    }
};

} // namespace

void enable() {
    auto& bus = ll::event::EventBus::getInstance();

    listeners[0] = bus.emplaceListener<ll::event::BeforeUIRenderEvent>([](ll::event::BeforeUIRenderEvent& event) {
        std::lock_guard lock(mutex);
        if (!scene || !client || &event.uiRenderContext().mClient != client) return;
        if (!ownsTop()) return;
        event.cancel();

        UIScene const& current = event.uiRenderContext().mCurrentScene;
        bool const     ours    = reinterpret_cast<AbstractScene const*>(&current) == scene.get();
        auto const     now     = Clock::now();
        ++renderSeen;
        if (ours) ++renderOurs;
        bool const draw = ours || renderDrawAll;
        if (now - renderWindow >= std::chrono::seconds(1)) {
            renderDrawAll = renderSeen >= RenderFallbackMinCalls && renderOurs == 0;
            renderWindow  = now;
            renderSeen = renderOurs = 0;
        }
        if (draw) render(event);
    });

    listeners[1] = bus.emplaceListener<ll::event::input::MouseInputEvent>([](ll::event::input::MouseInputEvent& event) {
        std::lock_guard lock(mutex);
        if (!ownsTop()) return;
        auto const btn = event.actionButtonId();
        if (btn == MouseAction::ActionMove || btn == MouseAction::ActionMoveRelative) return;
        if (btn == MouseAction::ActionWheel && inverseScale > 0 && std::isfinite(inverseScale)) {
            int const delta = static_cast<int>(event.buttonData());
            if (delta != 0) {
                pendingWheel = WheelEvent{event.x() * inverseScale, event.y() * inverseScale, delta};
            }
            event.cancel();
            return;
        }
        if (btn == MouseAction::ActionLeft && event.buttonData() == MouseAction::DataDown
            && inverseScale > 0 && std::isfinite(inverseScale)) {
            pendingClick = Click{event.x() * inverseScale, event.y() * inverseScale};
            event.cancel();
            return;
        }
        if (event.buttonData() != MouseAction::DataUp) event.cancel();
    });

    listeners[2] = bus.emplaceListener<ll::event::input::KeyInputEvent>([](ll::event::input::KeyInputEvent& event) {
        std::lock_guard lock(mutex);
        if (!ownsTop()) return;
        int const key = event.keyCode();
        if (event.isDown() && key == VK_ESCAPE) {
            event.cancel();
            if (!closing) {
                closing = true;
                modal::scheduleClose(*client, scene.get());
            }
            return;
        }
        if (filterEnabled && searchFocused) {
            if (event.isDown()) {
                if (key == VK_BACK) {
                    if (!searchText.empty()) {
                        searchText.pop_back();
                        indexPage       = 0;
                        needsReclassify = true;
                    }
                    event.cancel();
                    return;
                }
                if (key == VK_DELETE) {
                    if (!searchText.empty()) {
                        searchText.clear();
                        indexPage       = 0;
                        needsReclassify = true;
                    }
                    event.cancel();
                    return;
                }
                bool const shift = ((GetKeyState(VK_LSHIFT) | GetKeyState(VK_RSHIFT)) & 0x8000) != 0;
                if (auto ch = mapSearchKey(key, shift)) {
                    if (searchText.size() < 48) {
                        searchText.push_back(*ch);
                        indexPage       = 0;
                        needsReclassify = true;
                    }
                    event.cancel();
                    return;
                }
            }
            // Swallow key-up for typed characters while search box has focus
            if (key == VK_BACK || key == VK_DELETE || mapSearchKey(key, false).has_value()) {
                event.cancel();
            }
        }
    });

    listeners[3] = bus.emplaceListener<ll::event::ClientExitLevelEvent>([](auto&) {
        std::lock_guard lock(mutex);
        modal::clear(scene.get());
        clearPreviewTexture();
        clearState();
        pngDimensions.clear();
    });
}

void onPackReload() {
    std::lock_guard lock(mutex);
    clearItemCaches();
    pngDimensions.clear();
    needsReclassify = true;
    namespacesInit  = false;
    if (scene && client && !closing) {
        closing = true;
        pendingClick.reset();
        pendingWheel.reset();
        modal::scheduleClose(*client, scene.get());
    }
}

void disable() {
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& listener : listeners) {
        if (listener) bus.removeListener(listener);
        listener = nullptr;
    }
    std::lock_guard lock(mutex);
    modal::clear(scene.get());
    clearState();
    pngDimensions.clear();
}

} // namespace tacz::client::workbench
