#pragma once

class Player;

namespace tacz::server::apitest {

struct Report;

void shootChecks(Report& r, Player& player);
void reloadErrorChecks(Report& r, Player& player);

} // namespace tacz::server::apitest
