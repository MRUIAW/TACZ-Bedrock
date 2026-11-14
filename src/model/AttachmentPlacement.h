#pragma once
#include <glm/gtc/matrix_transform.hpp>
#include "model/GeoModel.h"

namespace tacz::model {
// AttachmentRender.java:60, after the gun locator's entire animated ancestor path.
inline glm::mat4 attachmentPlacement(glm::mat4 const& locator) {
    return glm::translate(locator,glm::vec3{0,-1.5f,0});
}
// Scope lens/reticle functional geometry is deferred; only the physical model is drawn.
inline Visit attachmentVisibility(Bone const& bone,Bone const*) {
    auto n=std::string_view(bone.name);
    if (n.starts_with("scope_view") || (n.starts_with("ocular") && n!="ocular_ring")
        || n.starts_with("division") || n=="laser_beam" || n.starts_with("laser_beam_")) return Visit::Hide;
    return Visit::Draw;
}
}
