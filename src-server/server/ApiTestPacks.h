#pragma once

#include <filesystem>

class Player;

namespace tacz::server::apitest {

struct Report;

void packChecks(Report& r, Player* player);
void registerExtraForTest(Report& r, std::filesystem::path const& path);

} // namespace tacz::server::apitest
