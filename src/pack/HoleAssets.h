#pragma once
#include "pack/GunPackLoader.h"
#include "model/BulletHole.h"

namespace tacz::pack {
// Resolve captured display identity, never whichever gun is held at impact time.
glm::vec3 holeTracer(GunPackRegistry const& packs,model::hole::Message const& message);
bool holeEnabled(GunPackRegistry const& packs,model::hole::Message const& message);
}
