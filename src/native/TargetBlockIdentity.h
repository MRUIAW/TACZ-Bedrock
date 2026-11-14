#pragma once

#include <string>

class Block;

namespace tacz::native {

// Once per process; called by server::bullet::enable before tick listeners.
void initializeTargetBlockIdentity();
bool serverHoleTarget(Block const& block);
std::string targetBlockIdentityDiagnostic();
char const* targetBlockIdentitySource();

} // namespace tacz::native
