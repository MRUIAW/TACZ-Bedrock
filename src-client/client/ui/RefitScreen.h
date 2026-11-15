#pragma once
#include <string>

class IClientInstance;

namespace tacz::client::refit {
void enable();
void disable();
void open(IClientInstance& client);
std::string status();
} // namespace tacz::client::refit
