#pragma once
#include <cstdint>
class Player;
namespace tacz::server::invwatch {
void observeHold(Player& player,uint64_t generation);
void setEnabled(bool enabled);
void dump();
void disable();
}
