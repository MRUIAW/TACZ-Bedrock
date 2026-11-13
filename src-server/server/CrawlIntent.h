#pragma once
class Level;
class Player;
namespace tacz::server::crawlintent {
void enable();
void tick(Level&);
void erase(Player&,bool disconnect=false);
void clear();
} // namespace tacz::server::crawlintent
