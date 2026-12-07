#pragma once
#include "model/ViewTurnInertia.h"
class IClientInstance;
class LocalPlayer;
namespace tacz::client::playback_compat {
struct ReplayFrame;
}
namespace tacz::client::turn {
struct Sample {
    model::ViewTurnFrame frame;
};
void tick();
void replayFrame(playback_compat::ReplayFrame const& frame);
void clear();
Sample sample(IClientInstance& client, LocalPlayer& player, float alpha);
} // namespace tacz::client::turn
