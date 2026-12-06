#pragma once

// Server -> client forwards of the gun events (Java network/message/event/ServerMessageGun*): the
// receiving client republishes them with LogicalSide::CLIENT. Optional, like the refit pair: a peer
// without the handler simply never sees CLIENT copies of other shooters' events.

#include <cstdint>
#include <optional>
#include <string>
#include "ll/api/network/packet/Packet.h"
#include "mc/deps/core/utility/BinaryStream.h"
#include "mc/deps/core/utility/ReadOnlyBinaryStream.h"

namespace tacz::net {

// ServerMessageGunDraw / FinishReload / Fire / FirePost / FireSelect / Melee / Reload / Shoot.
enum class GunEventKind : uint8_t { Draw, FinishReload, Fire, FirePost, FireSelect, Melee, Reload, Shoot, Count };

inline constexpr size_t MaxForwardedItemBytes = 64 * 1024;

class GunEventPacket final : public ll::network::PacketBase<GunEventPacket> {
public:
    static constexpr uint PacketVersion{1};
    static constexpr ll::network::PacketSide Side{ll::network::PacketSide::Client};
    static constexpr bool Optional{true};
    GunEventKind kind = GunEventKind::Draw;
    uint64_t     shooter = 0;  // runtime id
    std::string  previous;     // binary NBT of the previous gun item (Draw only), empty = air
    std::string  current;      // binary NBT of the gun item, empty = air
    bool         valid = false;
    GunEventPacket() = default;
    GunEventPacket(GunEventKind k, uint64_t id, std::string prev, std::string cur)
    : kind(k), shooter(id), previous(std::move(prev)), current(std::move(cur)), valid(true) {}
    void write(BinaryStream& stream) const override {
        stream.writeByte(static_cast<uchar>(kind), nullptr, nullptr);
        stream.writeUnsignedInt64(shooter, nullptr, nullptr);
        stream.writeString(previous, nullptr, nullptr);
        stream.writeString(current, nullptr, nullptr);
    }
    Bedrock::Result<void> read(ReadOnlyBinaryStream& stream) override {
        valid = false;
        auto k = stream.getByte();
        if (!k) return nonstd::make_unexpected(k.error());
        auto id = stream.getUnsignedInt64();
        if (!id) return nonstd::make_unexpected(id.error());
        auto prev = stream.getString(MaxForwardedItemBytes);
        if (!prev) return nonstd::make_unexpected(prev.error());
        auto cur = stream.getString(MaxForwardedItemBytes);
        if (!cur) return nonstd::make_unexpected(cur.error());
        if (*k >= static_cast<uchar>(GunEventKind::Count)) return {};
        kind = static_cast<GunEventKind>(*k);
        shooter = *id;
        previous = std::move(*prev);
        current = std::move(*cur);
        valid = true;
        return {};
    }
};

// ServerMessageGunHurt / ServerMessageGunKill. Runtime id 0 = no entity.
class GunHitEventPacket final : public ll::network::PacketBase<GunHitEventPacket> {
public:
    static constexpr uint PacketVersion{1};
    static constexpr ll::network::PacketSide Side{ll::network::PacketSide::Client};
    static constexpr bool Optional{true};
    bool        kill = false;
    uint64_t    bullet = 0;
    uint64_t    entity = 0;
    uint64_t    attacker = 0;
    std::string gunId;
    std::string gunDisplayId;
    float       amount = 0;
    bool        headshot = false;
    float       headshotMultiplier = 1;
    bool        valid = false;
    GunHitEventPacket() = default;
    void write(BinaryStream& stream) const override {
        stream.writeBool(kill, nullptr, nullptr);
        stream.writeUnsignedInt64(bullet, nullptr, nullptr);
        stream.writeUnsignedInt64(entity, nullptr, nullptr);
        stream.writeUnsignedInt64(attacker, nullptr, nullptr);
        stream.writeString(gunId, nullptr, nullptr);
        stream.writeString(gunDisplayId, nullptr, nullptr);
        stream.writeFloat(amount, nullptr, nullptr);
        stream.writeBool(headshot, nullptr, nullptr);
        stream.writeFloat(headshotMultiplier, nullptr, nullptr);
    }
    Bedrock::Result<void> read(ReadOnlyBinaryStream& stream) override {
        valid = false;
        auto k = stream.getBool();
        if (!k) return nonstd::make_unexpected(k.error());
        auto b = stream.getUnsignedInt64();
        if (!b) return nonstd::make_unexpected(b.error());
        auto e = stream.getUnsignedInt64();
        if (!e) return nonstd::make_unexpected(e.error());
        auto a = stream.getUnsignedInt64();
        if (!a) return nonstd::make_unexpected(a.error());
        auto g = stream.getString(256);
        if (!g) return nonstd::make_unexpected(g.error());
        auto d = stream.getString(256);
        if (!d) return nonstd::make_unexpected(d.error());
        auto amt = stream.getFloat();
        if (!amt) return nonstd::make_unexpected(amt.error());
        auto h = stream.getBool();
        if (!h) return nonstd::make_unexpected(h.error());
        auto m = stream.getFloat();
        if (!m) return nonstd::make_unexpected(m.error());
        kill = *k; bullet = *b; entity = *e; attacker = *a;
        gunId = std::move(*g); gunDisplayId = std::move(*d);
        amount = *amt; headshot = *h; headshotMultiplier = *m;
        valid = true;
        return {};
    }
};

} // namespace tacz::net
