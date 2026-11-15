// Compile-time regression checks against the actual packet types in both mod targets.
// Keep SDK-dependent headers out of the game-independent tacz-tests executable.
#include "net/AmmoVisualPacket.h"
#include "net/BulletHolePacket.h"
#include "net/BulletPacket.h"
#include "net/DebugPackets.h"
#include "net/GunPackets.h"
#include "net/ChargeInputPacket.h"
#include "net/CrawlIntentPacket.h"
#include "net/HitFeedbackPacket.h"
#include "net/UnloadPackets.h"
#include "net/MeleePackets.h"
#include "net/RefitPackets.h"

namespace tacz::net {
using ll::network::PacketSide;

static_assert(AimPacket::Side == PacketSide::Server && !AimPacket::Optional);
static_assert(ShootSprintPacket::Side == PacketSide::Server && !ShootSprintPacket::Optional);
static_assert(DrawPacket::Side == PacketSide::Server && !DrawPacket::Optional);
static_assert(ShootPacket::Side == PacketSide::Server && !ShootPacket::Optional);
static_assert(ChargeInputPacket::Side == PacketSide::Server && !ChargeInputPacket::Optional);
static_assert(CrawlIntentPacket::Side == PacketSide::Server && CrawlIntentPacket::Optional);
static_assert(FireSelectPacket::Side == PacketSide::Server && !FireSelectPacket::Optional);
static_assert(BoltPacket::Side == PacketSide::Server && !BoltPacket::Optional);
static_assert(ReloadPacket::Side == PacketSide::Server && !ReloadPacket::Optional);
static_assert(CancelReloadPacket::Side == PacketSide::Server && !CancelReloadPacket::Optional);
static_assert(SyncedShooterDataPacket::Side == PacketSide::Client && !SyncedShooterDataPacket::Optional);
static_assert(SyncedShooterDataPacket::PacketVersion == gun::sync::ProtocolRevision);
static_assert(BulletPacket::Side == PacketSide::Client && !BulletPacket::Optional);
static_assert(BulletPlacementPacket::Side == PacketSide::Client && !BulletPlacementPacket::Optional);
static_assert(BulletHolePacket::Side == PacketSide::Client && !BulletHolePacket::Optional);
static_assert(AmmoVisualPacket::Side == PacketSide::Client && !AmmoVisualPacket::Optional);
static_assert(HitFeedbackPacket::Side == PacketSide::Client && !HitFeedbackPacket::Optional);
static_assert(DebugActionPacket::Side == PacketSide::Server && DebugActionPacket::Optional);
static_assert(HoleDiagnosticPacket::Side == PacketSide::Server && HoleDiagnosticPacket::Optional);
static_assert(DebugAckPacket::Side == PacketSide::Client && DebugAckPacket::Optional);
static_assert(HitDiagnosticPacket::Side == PacketSide::Client && HitDiagnosticPacket::Optional);
static_assert(AnimationDebugPacket::Side == PacketSide::Client && AnimationDebugPacket::Optional);
static_assert(UnloadRequestPacket::Side == PacketSide::Server && UnloadRequestPacket::Optional);
static_assert(UnloadResultPacket::Side == PacketSide::Client && UnloadResultPacket::Optional);
static_assert(UnloadRequestPacket::PacketVersion == gun::unload::Revision && gun::unload::Revision == 2);
static_assert(UnloadResultPacket::PacketVersion == UnloadRequestPacket::PacketVersion);
static_assert(gun::sync::ProtocolRevision == 5); // explicit authority-scope schema
static_assert(RefitRequestPacket::Side == PacketSide::Server && RefitRequestPacket::Optional);
static_assert(RefitResultPacket::Side == PacketSide::Client && RefitResultPacket::Optional);
static_assert(RefitRequestPacket::PacketVersion == gun::refit::Revision && gun::refit::Revision == 1);
static_assert(RefitResultPacket::PacketVersion == RefitRequestPacket::PacketVersion);
static_assert(MeleeRequestPacket::Side == PacketSide::Server && MeleeRequestPacket::Optional);
static_assert(MeleeActionPacket::Side == PacketSide::Client && MeleeActionPacket::Optional);
static_assert(MeleeRequestPacket::PacketVersion == gun::melee::Revision && gun::melee::Revision == 1);
static_assert(MeleeActionPacket::PacketVersion == MeleeRequestPacket::PacketVersion);
} // namespace tacz::net
