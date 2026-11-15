#pragma once
#include <string>

class IClientInstance;

namespace tacz::client::refit {
void load();
void enable();
void disable();
void open(IClientInstance& client);
std::string status();
} // namespace tacz::client::refit
