#include "pack/ZipPackSource.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <zlib.h>

namespace tacz::pack {
namespace {

constexpr uint32_t kLocalHeaderSig       = 0x04034b50u;
constexpr uint32_t kCentralDirSig        = 0x02014b50u;
constexpr uint32_t kEocdSig              = 0x06054b50u;
constexpr uint32_t kZip64EocdLocatorSig  = 0x07064b50u;
constexpr uint32_t kZip64EocdSig         = 0x06064b50u;
constexpr uint16_t kZip64ExtraId         = 0x0001u;

constexpr uint16_t kMethodStored         = 0u;
constexpr uint16_t kMethodDeflated       = 8u;
constexpr uint16_t kFlagEncrypted        = 0x0001u;

constexpr size_t   kEocdFixedSize        = 22;
constexpr size_t   kZip64LocatorSize     = 20;
constexpr size_t   kZip64EocdFixedSize   = 56;
constexpr size_t   kCentralDirFixedSize  = 46;
constexpr size_t   kLocalHeaderFixedSize = 30;
constexpr uint64_t kMaxZipCommentSize    = 65535;
constexpr uint64_t kMaxEntrySize         = 256ULL * 1024ULL * 1024ULL; // 256 MiB guard against zip bombs
constexpr uint64_t kMaxCentralDirSize    = 256ULL * 1024ULL * 1024ULL;

[[nodiscard]] uint16_t readU16(uint8_t const* p) noexcept {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

[[nodiscard]] uint32_t readU32(uint8_t const* p) noexcept {
    return static_cast<uint32_t>(p[0])
         | (static_cast<uint32_t>(p[1]) << 8)
         | (static_cast<uint32_t>(p[2]) << 16)
         | (static_cast<uint32_t>(p[3]) << 24);
}

[[nodiscard]] uint64_t readU64(uint8_t const* p) noexcept {
    return static_cast<uint64_t>(readU32(p))
         | (static_cast<uint64_t>(readU32(p + 4)) << 32);
}

[[nodiscard]] std::string toUtf8String(std::filesystem::path const& path) {
    auto u8 = path.generic_u8string();
    return {reinterpret_cast<char const*>(u8.data()), u8.size()};
}

// Normalizes an archive entry or query path:
// - rejects NUL bytes and ".." path traversal segments
// - converts '\' to '/'
// - strips leading "./" and '/'
// - when `isPrefix` is false, ignores empty paths and directory paths ending with '/'
[[nodiscard]] std::optional<std::string> normalizeZipPath(std::string_view raw, bool isPrefix) {
    if (raw.find('\0') != std::string_view::npos) {
        return std::nullopt;
    }

    std::string normalized;
    normalized.reserve(raw.size());
    for (char ch : raw) {
        normalized.push_back(ch == '\\' ? '/' : ch);
    }

    size_t start = 0;
    while (start < normalized.size()) {
        if (normalized[start] == '/') {
            ++start;
        } else if (start + 1 < normalized.size() && normalized[start] == '.' && normalized[start + 1] == '/') {
            start += 2;
        } else {
            break;
        }
    }
    if (start > 0) {
        normalized.erase(0, start);
    }

    if (!isPrefix && (normalized.empty() || normalized.back() == '/')) {
        return std::nullopt;
    }

    if (normalized.empty()) {
        return normalized; // empty prefix is valid when `isPrefix == true`
    }

    // Validate segments against "." and ".." traversal.
    std::string cleaned;
    cleaned.reserve(normalized.size());
    size_t pos = 0;
    while (pos < normalized.size()) {
        size_t next = normalized.find('/', pos);
        bool hasSlash = (next != std::string::npos);
        std::string_view seg = hasSlash
            ? std::string_view(normalized).substr(pos, next - pos)
            : std::string_view(normalized).substr(pos);

        if (seg == "..") {
            return std::nullopt;
        }
        if (!seg.empty() && seg != ".") {
            if (!cleaned.empty()) {
                cleaned.push_back('/');
            }
            cleaned.append(seg);
        }

        if (!hasSlash) {
            break;
        }
        pos = next + 1;
    }

    if (isPrefix) {
        if (normalized.back() == '/' && !cleaned.empty()) {
            cleaned.push_back('/');
        }
        return cleaned;
    }

    if (cleaned.empty()) {
        return std::nullopt;
    }
    return cleaned;
}

struct TransparentStringHash {
    using is_transparent = void;

    [[nodiscard]] size_t operator()(std::string_view sv) const noexcept {
        return std::hash<std::string_view>{}(sv);
    }

    [[nodiscard]] size_t operator()(std::string const& s) const noexcept {
        return std::hash<std::string_view>{}(s);
    }
};

struct ZipEntry {
    uint64_t localHeaderOffset = 0;
    uint64_t compressedSize    = 0;
    uint64_t uncompressedSize  = 0;
    uint32_t crc32             = 0;
    uint16_t method            = 0;
    uint16_t flags             = 0;
};

using EntryMap = std::unordered_map<std::string, ZipEntry, TransparentStringHash, std::equal_to<>>;

struct InflateGuard {
    z_stream& stream;
    ~InflateGuard() { ::inflateEnd(&stream); }
};

class ZipPackSource final : public PackSource {
public:
    ZipPackSource(
        std::filesystem::path   archivePath,
        std::string             name,
        EntryMap                entries,
        std::vector<std::string> sortedPaths
    )
        : mArchivePath(std::move(archivePath))
        , mName(std::move(name))
        , mEntries(std::move(entries))
        , mSortedPaths(std::move(sortedPaths)) {}

    [[nodiscard]] std::string const& name() const override { return mName; }

    [[nodiscard]] std::vector<std::string> list(std::string_view prefix) const override {
        auto normPrefix = normalizeZipPath(prefix, true);
        if (!normPrefix) {
            return {};
        }

        std::vector<std::string> out;
        auto it = std::ranges::lower_bound(mSortedPaths, *normPrefix);
        for (; it != mSortedPaths.end() && it->starts_with(*normPrefix); ++it) {
            out.push_back(*it);
        }
        return out;
    }

    [[nodiscard]] bool contains(std::string_view path) const override {
        auto norm = normalizeZipPath(path, false);
        if (!norm) {
            return false;
        }
        return mEntries.contains(*norm);
    }

    [[nodiscard]] std::optional<std::string> read(std::string_view path) const override {
        auto norm = normalizeZipPath(path, false);
        if (!norm) {
            return std::nullopt;
        }

        auto it = mEntries.find(*norm);
        if (it == mEntries.end()) {
            return std::nullopt;
        }
        ZipEntry const& entry = it->second;

        if ((entry.flags & kFlagEncrypted) != 0) {
            return std::nullopt;
        }
        if (entry.uncompressedSize > kMaxEntrySize || entry.compressedSize > kMaxEntrySize) {
            return std::nullopt;
        }
        if (entry.localHeaderOffset > static_cast<uint64_t>(std::numeric_limits<std::streamoff>::max())) {
            return std::nullopt;
        }

        std::ifstream file(mArchivePath, std::ios::binary);
        if (!file) {
            return std::nullopt;
        }

        file.seekg(static_cast<std::streamoff>(entry.localHeaderOffset), std::ios::beg);
        if (!file) {
            return std::nullopt;
        }

        std::array<uint8_t, kLocalHeaderFixedSize> lh{};
        file.read(reinterpret_cast<char*>(lh.data()), static_cast<std::streamsize>(lh.size()));
        if (!file || static_cast<size_t>(file.gcount()) != lh.size()) {
            return std::nullopt;
        }
        if (readU32(lh.data()) != kLocalHeaderSig) {
            return std::nullopt;
        }

        uint16_t const localNameLen  = readU16(lh.data() + 26);
        uint16_t const localExtraLen = readU16(lh.data() + 28);
        auto const     skipBytes     = static_cast<std::streamoff>(localNameLen) + static_cast<std::streamoff>(localExtraLen);
        if (skipBytes > 0) {
            file.seekg(skipBytes, std::ios::cur);
            if (!file) {
                return std::nullopt;
            }
        }

        if (entry.method == kMethodStored) {
            if (entry.compressedSize != entry.uncompressedSize) {
                return std::nullopt;
            }
            std::string out(static_cast<size_t>(entry.uncompressedSize), '\0');
            if (!out.empty()) {
                file.read(out.data(), static_cast<std::streamsize>(out.size()));
                if (!file || static_cast<size_t>(file.gcount()) != out.size()) {
                    return std::nullopt;
                }
            }
            uLong const actualCrc = ::crc32_z(0L, reinterpret_cast<Bytef const*>(out.data()), out.size());
            if (static_cast<uint32_t>(actualCrc) != entry.crc32) {
                return std::nullopt;
            }
            return out;
        }

        if (entry.method == kMethodDeflated) {
            if (entry.compressedSize == 0) {
                return std::nullopt;
            }
            std::vector<uint8_t> compressed(static_cast<size_t>(entry.compressedSize));
            file.read(reinterpret_cast<char*>(compressed.data()), static_cast<std::streamsize>(compressed.size()));
            if (!file || static_cast<size_t>(file.gcount()) != compressed.size()) {
                return std::nullopt;
            }

            z_stream zs{};
            if (::inflateInit2(&zs, -MAX_WBITS) != Z_OK) {
                return std::nullopt;
            }
            InflateGuard guard{zs};

            zs.next_in  = reinterpret_cast<Bytef*>(compressed.data());
            zs.avail_in = static_cast<uInt>(compressed.size());

            std::string out(static_cast<size_t>(entry.uncompressedSize), '\0');
            if (entry.uncompressedSize == 0) {
                Bytef scratch = 0;
                zs.next_out   = &scratch;
                zs.avail_out  = 1;
                int const ret = ::inflate(&zs, Z_FINISH);
                if (ret != Z_STREAM_END || zs.total_out != 0) {
                    return std::nullopt;
                }
            } else {
                zs.next_out   = reinterpret_cast<Bytef*>(out.data());
                zs.avail_out  = static_cast<uInt>(out.size());
                int const ret = ::inflate(&zs, Z_FINISH);
                if (ret != Z_STREAM_END || zs.total_out != entry.uncompressedSize) {
                    return std::nullopt;
                }
            }

            uLong const actualCrc = ::crc32_z(0L, reinterpret_cast<Bytef const*>(out.data()), out.size());
            if (static_cast<uint32_t>(actualCrc) != entry.crc32) {
                return std::nullopt;
            }
            return out;
        }

        return std::nullopt;
    }

private:
    std::filesystem::path    mArchivePath;
    std::string              mName;
    EntryMap                 mEntries;
    std::vector<std::string> mSortedPaths;
};

[[nodiscard]] bool parseZip64Extra(
    uint8_t const* extra,
    size_t         extraLen,
    uint64_t&      uncompSize,
    uint64_t&      compSize,
    uint64_t&      localOffset,
    uint32_t&      diskStart
) {
    size_t pos = 0;
    while (pos + 4 <= extraLen) {
        uint16_t const tag      = readU16(extra + pos);
        uint16_t const dataSize = readU16(extra + pos + 2);
        pos += 4;
        if (pos + dataSize > extraLen) {
            return false;
        }

        if (tag == kZip64ExtraId) {
            size_t cur = 0;
            if (uncompSize == 0xFFFFFFFFu) {
                if (cur + 8 > dataSize) return false;
                uncompSize = readU64(extra + pos + cur);
                cur += 8;
            }
            if (compSize == 0xFFFFFFFFu) {
                if (cur + 8 > dataSize) return false;
                compSize = readU64(extra + pos + cur);
                cur += 8;
            }
            if (localOffset == 0xFFFFFFFFu) {
                if (cur + 8 > dataSize) return false;
                localOffset = readU64(extra + pos + cur);
                cur += 8;
            }
            if (diskStart == 0xFFFFu) {
                if (cur + 4 > dataSize) return false;
                diskStart = readU32(extra + pos + cur);
                cur += 4;
            }
        }

        pos += dataSize;
    }
    return pos == extraLen;
}

} // namespace

std::unique_ptr<PackSource> openZipPack(std::filesystem::path const& archivePath) {
    std::ifstream file(archivePath, std::ios::binary | std::ios::ate);
    if (!file) {
        return nullptr;
    }

    std::streampos const endPos = file.tellg();
    if (endPos < static_cast<std::streamoff>(kEocdFixedSize)) {
        return nullptr;
    }
    uint64_t const fileSize = static_cast<uint64_t>(endPos);

    uint64_t const tailSize = std::min<uint64_t>(fileSize, kMaxZipCommentSize + kEocdFixedSize);
    uint64_t const tailStart = fileSize - tailSize;
    file.seekg(static_cast<std::streamoff>(tailStart), std::ios::beg);
    if (!file) {
        return nullptr;
    }

    std::vector<uint8_t> tail(static_cast<size_t>(tailSize));
    file.read(reinterpret_cast<char*>(tail.data()), static_cast<std::streamsize>(tail.size()));
    if (!file || static_cast<size_t>(file.gcount()) != tail.size()) {
        return nullptr;
    }

    std::optional<size_t> eocdTailPos;
    for (size_t pos = tail.size() - kEocdFixedSize;; --pos) {
        if (readU32(tail.data() + pos) == kEocdSig) {
            uint16_t const commentLen = readU16(tail.data() + pos + 20);
            if (pos + kEocdFixedSize + commentLen == tail.size()) {
                eocdTailPos = pos;
                break;
            }
        }
        if (pos == 0) {
            break;
        }
    }
    if (!eocdTailPos) {
        return nullptr;
    }

    uint64_t const eocdOffset = tailStart + *eocdTailPos;
    uint8_t const* eocd       = tail.data() + *eocdTailPos;

    uint16_t const diskNum      = readU16(eocd + 4);
    uint16_t const cdStartDisk  = readU16(eocd + 6);
    uint16_t const diskEntries  = readU16(eocd + 8);
    uint16_t const totalEntries16 = readU16(eocd + 10);
    uint32_t const cdSize32     = readU32(eocd + 12);
    uint32_t const cdOffset32   = readU32(eocd + 16);

    uint64_t totalEntries = totalEntries16;
    uint64_t cdSize       = cdSize32;
    uint64_t cdOffset     = cdOffset32;
    bool     hasZip64     = false;

    if (eocdOffset >= kZip64LocatorSize) {
        std::array<uint8_t, kZip64LocatorSize> loc{};
        file.seekg(static_cast<std::streamoff>(eocdOffset - kZip64LocatorSize), std::ios::beg);
        if (!file) {
            return nullptr;
        }
        file.read(reinterpret_cast<char*>(loc.data()), static_cast<std::streamsize>(loc.size()));
        if (!file || static_cast<size_t>(file.gcount()) != loc.size()) {
            return nullptr;
        }

        if (readU32(loc.data()) == kZip64EocdLocatorSig) {
            uint32_t const zip64Disk       = readU32(loc.data() + 4);
            uint64_t const zip64EocdOffset = readU64(loc.data() + 8);
            uint32_t const totalDisks      = readU32(loc.data() + 16);
            if (zip64Disk != 0 || totalDisks != 1) {
                return nullptr;
            }
            if (zip64EocdOffset > eocdOffset - kZip64LocatorSize
                || (eocdOffset - kZip64LocatorSize - zip64EocdOffset) < kZip64EocdFixedSize) {
                return nullptr;
            }

            std::array<uint8_t, kZip64EocdFixedSize> z64{};
            file.seekg(static_cast<std::streamoff>(zip64EocdOffset), std::ios::beg);
            if (!file) {
                return nullptr;
            }
            file.read(reinterpret_cast<char*>(z64.data()), static_cast<std::streamsize>(z64.size()));
            if (!file || static_cast<size_t>(file.gcount()) != z64.size()) {
                return nullptr;
            }
            if (readU32(z64.data()) != kZip64EocdSig) {
                return nullptr;
            }

            uint64_t const z64RecordSize = readU64(z64.data() + 4);
            if (z64RecordSize < 44) {
                return nullptr;
            }
            uint32_t const zDisk        = readU32(z64.data() + 16);
            uint32_t const zCdDisk      = readU32(z64.data() + 20);
            uint64_t const zDiskEntries = readU64(z64.data() + 24);
            uint64_t const zTotalEntries = readU64(z64.data() + 32);
            uint64_t const zCdSize      = readU64(z64.data() + 40);
            uint64_t const zCdOffset    = readU64(z64.data() + 48);

            if (zDisk != 0 || zCdDisk != 0 || zDiskEntries != zTotalEntries) {
                return nullptr;
            }
            totalEntries = zTotalEntries;
            cdSize       = zCdSize;
            cdOffset     = zCdOffset;
            hasZip64     = true;
        }
    }

    if (!hasZip64) {
        if (diskNum != 0 || cdStartDisk != 0 || diskEntries != totalEntries16) {
            return nullptr;
        }
        if (totalEntries16 == 0xFFFFu || cdSize32 == 0xFFFFFFFFu || cdOffset32 == 0xFFFFFFFFu) {
            return nullptr;
        }
    }

    if (cdSize > kMaxCentralDirSize || cdOffset > fileSize || cdSize > fileSize - cdOffset) {
        return nullptr;
    }
    if (totalEntries > cdSize / kCentralDirFixedSize) {
        return nullptr;
    }

    std::vector<uint8_t> cd(static_cast<size_t>(cdSize));
    if (!cd.empty()) {
        file.seekg(static_cast<std::streamoff>(cdOffset), std::ios::beg);
        if (!file) {
            return nullptr;
        }
        file.read(reinterpret_cast<char*>(cd.data()), static_cast<std::streamsize>(cd.size()));
        if (!file || static_cast<size_t>(file.gcount()) != cd.size()) {
            return nullptr;
        }
    }

    EntryMap entries;
    entries.reserve(static_cast<size_t>(totalEntries));

    size_t offset = 0;
    for (uint64_t i = 0; i < totalEntries; ++i) {
        if (offset + kCentralDirFixedSize > cd.size()) {
            return nullptr;
        }
        uint8_t const* rec = cd.data() + offset;
        if (readU32(rec) != kCentralDirSig) {
            return nullptr;
        }

        uint16_t const flags      = readU16(rec + 8);
        uint16_t const method     = readU16(rec + 10);
        uint32_t const crc        = readU32(rec + 16);
        uint64_t       compSize   = readU32(rec + 20);
        uint64_t       uncompSize = readU32(rec + 24);
        uint16_t const nameLen    = readU16(rec + 28);
        uint16_t const extraLen   = readU16(rec + 30);
        uint16_t const commentLen = readU16(rec + 32);
        uint32_t       diskStart  = readU16(rec + 34);
        uint64_t       localOff   = readU32(rec + 42);

        size_t const recordLen = kCentralDirFixedSize + nameLen + extraLen + commentLen;
        if (offset + recordLen > cd.size()) {
            return nullptr;
        }

        if (extraLen > 0) {
            if (!parseZip64Extra(rec + kCentralDirFixedSize + nameLen, extraLen, uncompSize, compSize, localOff, diskStart)) {
                return nullptr;
            }
        }

        if (diskStart != 0) {
            return nullptr;
        }
        if (localOff > fileSize || fileSize - localOff < kLocalHeaderFixedSize) {
            return nullptr;
        }

        std::string_view rawName(reinterpret_cast<char const*>(rec + kCentralDirFixedSize), nameLen);
        if (auto normPath = normalizeZipPath(rawName, false)) {
            entries.insert_or_assign(
                std::move(*normPath),
                ZipEntry{
                    .localHeaderOffset = localOff,
                    .compressedSize    = compSize,
                    .uncompressedSize  = uncompSize,
                    .crc32             = crc,
                    .method            = method,
                    .flags             = flags,
                }
            );
        }

        offset += recordLen;
    }

    if (offset != cd.size()) {
        return nullptr;
    }

    std::vector<std::string> sortedPaths;
    sortedPaths.reserve(entries.size());
    for (auto const& [path, _] : entries) {
        sortedPaths.push_back(path);
    }
    std::ranges::sort(sortedPaths);

    return std::make_unique<ZipPackSource>(
        archivePath,
        toUtf8String(archivePath.filename()),
        std::move(entries),
        std::move(sortedPaths)
    );
}

} // namespace tacz::pack
