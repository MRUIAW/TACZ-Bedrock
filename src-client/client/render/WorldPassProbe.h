#pragma once

class BaseActorRenderContext;
class IClientInstance;

namespace tacz::client::render::worldprobe {
// TEMPORARY: remove by reverting the probe commit after the live test.
void enable();
void disable();
void releaseWorld(IClientInstance const* client);
void frame();
void firstPerson(BaseActorRenderContext& context);
}
