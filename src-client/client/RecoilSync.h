#pragma once
#include <cstdint>
class Player;
namespace tacz::client::recoilsync {
void enable();
void disable();
void frame(Player const& player,uint64_t world,uint64_t clientTick);
void clear();
void sentInput(uint64_t world,uint64_t tick);
}
