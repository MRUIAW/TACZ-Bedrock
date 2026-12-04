#pragma once

namespace tacz::api::event::common {

// Mirrors com.tacz.guns.api.event.common.KubeJSGunEventPoster.
// Note: Bedrock Edition does not have KubeJS; this interface is intentionally a no-op stub
// kept for API parity with Java TaCZ.
template <class EventT>
struct KubeJSGunEventPoster {
    void postEventToKubeJS() const noexcept {}
};

} // namespace tacz::api::event::common
