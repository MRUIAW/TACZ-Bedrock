#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "model/ArmSkinRules.h"
#include "model/SkinMetadataRules.h"
#include "model/SkinHandleRules.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"

class IClientInstance;
class LocalPlayer;
struct BedrockTextureData;

namespace tacz::client::render {

void enableSkinTextureSource();
void disableSkinTextureSource();
void clearSkinTextureSource(); // revoke selected candidate; callback catalog stays dtor-tracked
void armSkinDiagnostics(int count); // 0 stops; at most 64 decision changes, 30 seconds
void setSkinMetadataStrict(bool strict); // client-only, process-local; default relaxed
bool diagnoseSkinThreads(); // explicit command only; one read-only snapshot, false without a local world
bool probeSkinObject(); // explicit command only; independent field validation, no rendering changes

struct RenderSkinTexture {
    std::weak_ptr<void> skinOwner;
    std::shared_ptr<BedrockTextureData const> texture; // current draw only, not a weak event snapshot
    std::optional<mce::ClientTexture> handle; // owning copy for this synchronous render draw
    std::string fullId, geometry;
    uint64_t revision = 0;
    uint64_t ownerThreadHash = 0;
    uint32_t width = 0, height = 0;
    uint8_t armRaw = 3;
    bool slim = false;
    bool strict = false, metadataRead = false, storedMetadataRead = false;
    model::SkinMetadataFields metadata, storedMetadata;
    model::SkinMetadataDecision metadataDecision, storedMetadataDecision;
    model::SkinHandleEvidence handleEvidence;
    char const* widthSource = "default-steve-unknown-geometry";
    char const* reason = "skin-ref-missing";
    char const* ownerState = "not-checked";
    char const* ownerScope = "none";
};

// Only called from the authorized owning renderFirstPerson/world pass. No global/menu queries.
RenderSkinTexture findRenderSkinTexture(IClientInstance& client, LocalPlayer& player);
void diagnoseArmSkin(RenderSkinTexture const& skin, uint64_t world);

} // namespace tacz::client::render
