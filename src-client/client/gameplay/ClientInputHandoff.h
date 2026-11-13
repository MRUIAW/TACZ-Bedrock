#pragma once

#include <mutex>

namespace tacz::client::inputhandoff {
std::recursive_mutex& mutex();
bool synthetic();
bool enabled();
void releaseVanilla(char button);
void enable();
void disable();
} // namespace tacz::client::inputhandoff
