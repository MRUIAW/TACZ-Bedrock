#pragma once
#include <string>
class Player;
namespace tacz::nbt {
// Empty result means success. Mutations run only on the server command thread.
std::string attachInventoryItem(Player& player,int sourceSlot);
std::string detachInventoryItem(Player& player,std::string const& type);
}
