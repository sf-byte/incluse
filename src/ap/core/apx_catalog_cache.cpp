#include "apx_binary_io.hpp"
#include "apx_catalog_cache.hpp"
#include <array>
#include <cstring>
#include <algorithm>
#include <deque>
#include <mutex>
#include <system_error>

namespace {
    constexpr uint32_t kCacheVersion = 5;
    constexpr uint32_t kMaxPayload = apxio::kMaxCatalogPayload;
    constexpr size_t kSampleBytes = 4096;
    constexpr uint64_t kHashOffset = 14695981039346656037ull;
    constexpr uint64_t kHashPrime = 1099511628211ull;
    constexpr size_t kMaxMemoryCacheEntries = 12;

    struct MemoryCacheEntry {
        std::string normalizedPath;
        APXCatalogFileIdentity identity{};
        std::vector<uint8_t> payload;
    };

    std::mutex g_memoryCacheMutex;
    std::deque<MemoryCacheEntry> g_memoryCache;

    std::string normalizeCacheKey_(std::filesystem::path const& apxPath) {
        return apxPath.lexically_normal().string();
    }

    #pragma pack(push, 1)
    struct CacheHeader {
        char magic[4];
        uint32_t version;
        uint64_t fileSize;
        int64_t writeTime;
        uint64_t sampledHash;
        uint64_t payloadHash;
        uint32_t payloadSize;
    };
    #pragma pack(pop)

    using FileIdentity = APXCatalogFileIdentity;

    uint64_t hashBytes_(uint64_t hash, const uint8_t* data, size_t size) {
        for (size_t i = 0; i < size; ++i) {
            hash = (hash ^ data[i]) * kHashPrime;
        }
        return hash;
    }

    uint64_t payloadHash_(std::vector<uint8_t> const& payload) {
        return hashBytes_(kHashOffset, payload.data(), payload.size());
    }

    bool getFileIdentity_(std::filesystem::path const& path, FileIdentity& out) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(path, ec) || ec) return false;

        ec.clear();
        const auto size = std::filesystem::file_size(path, ec);
        if (ec || size < 8) return false;

        ec.clear();
        const auto writeTime = std::filesystem::last_write_time(path, ec);
        if (ec) return false;

        apxio::Reader in(path, apxio::Mode::Read);
        if (!in) return false;

        const uint64_t offsets[] = {
            0,
            static_cast<uint64_t>(size / 2),
            static_cast<uint64_t>(size > kSampleBytes ? size - kSampleBytes : 0)
        };
        std::array<uint8_t, kSampleBytes> sample{};
        uint64_t hash = kHashOffset;
        for (uint64_t offset : offsets) {
            in.clear();
            in.seekg(static_cast<int64_t>(offset), apxio::Origin::Begin);
            if (!in) return false;
            const auto count = static_cast<size_t>(std::min<uint64_t>(kSampleBytes, size - offset));
            in.read(reinterpret_cast<char*>(sample.data()), count);
            if (!in) return false;
            hash = hashBytes_(hash, sample.data(), static_cast<size_t>(count));
        }

        out.size = static_cast<uint64_t>(size);
        out.writeTime = static_cast<int64_t>(writeTime.time_since_epoch().count());
        out.sampledHash = hash;
        return true;
    }

    std::filesystem::path cachePath_(std::filesystem::path const& apxPath) {
        auto path = apxPath;
        path += ".idx";
        return path;
    }
}

bool getAPXCatalogFileIdentity(
    std::filesystem::path const& apxPath,
    APXCatalogFileIdentity& out
) {
    return getFileIdentity_(apxPath, out);
}

bool loadAPXCatalogCache(std::filesystem::path const& apxPath, std::vector<uint8_t>& payload) {
    payload.clear();

    FileIdentity identity{};
    if (!getFileIdentity_(apxPath, identity)) return false;

    // [INCLUSE] Check in-memory catalog cache first (0 disk writes, <0.1ms lookup).
    {
        auto const key = normalizeCacheKey_(apxPath);
        std::lock_guard<std::mutex> lock(g_memoryCacheMutex);
        for (auto const& entry : g_memoryCache) {
            if (entry.normalizedPath == key &&
                entry.identity.size == identity.size &&
                entry.identity.writeTime == identity.writeTime &&
                entry.identity.sampledHash == identity.sampledHash) {
                payload = entry.payload;
                return true;
            }
        }
    }

    auto path = cachePath_(apxPath);
    apxio::Reader in(path, apxio::Mode::ReadAtEnd);
    if (!in) return false;

    const auto fileSize = in.tellg();
    if (fileSize < static_cast<int64_t>(sizeof(CacheHeader)) ||
        fileSize > static_cast<int64_t>(sizeof(CacheHeader) + kMaxPayload)) return false;

    in.seekg(0);
    CacheHeader hdr{};
    in.read(reinterpret_cast<char*>(&hdr), sizeof(hdr));
    if (!in || std::memcmp(hdr.magic, "APCI", 4) != 0 || hdr.version != kCacheVersion ||
        hdr.fileSize != identity.size || hdr.writeTime != identity.writeTime ||
        hdr.sampledHash != identity.sampledHash || hdr.payloadSize > kMaxPayload ||
        fileSize != static_cast<int64_t>(sizeof(hdr) + hdr.payloadSize)) return false;

    std::vector<uint8_t> readPayload(hdr.payloadSize);
    if (hdr.payloadSize) {
        in.read(reinterpret_cast<char*>(readPayload.data()), hdr.payloadSize);
        if (!in) return false;
    }
    if (payloadHash_(readPayload) != hdr.payloadHash) return false;

    // Also warm the in-memory cache so subsequent opens in DTLayer / PlayLayer don't even hit disk.
    {
        auto const key = normalizeCacheKey_(apxPath);
        std::lock_guard<std::mutex> lock(g_memoryCacheMutex);
        g_memoryCache.erase(
            std::remove_if(g_memoryCache.begin(), g_memoryCache.end(),
                [&](MemoryCacheEntry const& e) { return e.normalizedPath == key; }),
            g_memoryCache.end()
        );
        if (g_memoryCache.size() >= kMaxMemoryCacheEntries) {
            g_memoryCache.pop_front();
        }
        g_memoryCache.push_back(MemoryCacheEntry{ key, identity, readPayload });
    }

    payload = std::move(readPayload);
    return true;
}

bool saveAPXCatalogCache(
    std::filesystem::path const& apxPath,
    std::vector<uint8_t> const& payload,
    APXCatalogFileIdentity const& expectedIdentity
) {
    // [INCLUSE] Strictly read-only on disk: never write .idx/.tmp files into Attempt Playback's save directory,
    // but cache the parsed catalog index in RAM so opening DTLayer / Recordings / PlayLayer never re-scans the .apx!
    if (apxPath.empty() || payload.size() > kMaxPayload) return true;

    auto const key = normalizeCacheKey_(apxPath);
    std::lock_guard<std::mutex> lock(g_memoryCacheMutex);
    g_memoryCache.erase(
        std::remove_if(g_memoryCache.begin(), g_memoryCache.end(),
            [&](MemoryCacheEntry const& e) { return e.normalizedPath == key; }),
        g_memoryCache.end()
    );
    if (g_memoryCache.size() >= kMaxMemoryCacheEntries) {
        g_memoryCache.pop_front();
    }
    g_memoryCache.push_back(MemoryCacheEntry{ key, expectedIdentity, payload });
    return true;
}
