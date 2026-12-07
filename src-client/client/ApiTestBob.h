#pragma once

#include <string>

namespace tacz::server::apitest {
struct Report;
}

namespace tacz::client::apitest {

void bobChecks(server::apitest::Report& r);

/// Starts counting hand BobView events and sets whether the listener cancels them.
void setCancelHandBobView(bool cancel);
/// Reports the current mode and the count since the listener was installed.
std::string bobStatus();
/// Removes the listener and resets the count.
void disableBobTest();

} // namespace tacz::client::apitest
