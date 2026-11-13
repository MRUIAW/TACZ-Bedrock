#pragma once
#include <cstdint>
#include "gun/CrawlObservability.h"
class Level;
namespace tacz::client::crawlintent {
bool active();
void registerCommands();
void clear();
void refresh();
void key(bool down,bool eligible,gun::crawltrial::diagnostics::Gates gates);
void tick(Level&,uint64_t completed);
} // namespace tacz::client::crawlintent
