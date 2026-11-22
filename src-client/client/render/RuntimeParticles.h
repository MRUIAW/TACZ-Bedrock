#pragma once

#include <cstdint>
#include <string_view>

class IClientInstance;
class Vec3;

namespace tacz::client::render {

// Call from the client update or render thread with the active world token.
void syncRuntimeParticles(IClientInstance& client, uint64_t worldToken);

// True means the named particle request was submitted to Bedrock.
bool emitRuntimeParticle(IClientInstance& client, std::string_view id, Vec3 const& pos, float muzzleScale = 1.f);
bool emitRuntimeParticle(IClientInstance& client, std::string_view id, Vec3 const& pos,
    float muzzleScale, float smokeScale, float initialSpeedScale, float smokeParticleCount);

void releaseRuntimeParticles(IClientInstance const* client = nullptr);

} // namespace tacz::client::render
