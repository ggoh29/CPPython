#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace cppython {

inline std::uint64_t fasthash_mix(std::uint64_t h) {
    h ^= h >> 23;
    h *= 0x2127599bf4325c37ULL;
    h ^= h >> 47;
    return h;
}

inline std::uint64_t fasthash64(const void* buf, std::size_t len, std::uint64_t seed = 0) {
    constexpr std::uint64_t m = 0x880355f21e6d1965ULL;
    std::uint64_t h = seed ^ (len * m);

    const auto* p = static_cast<const unsigned char*>(buf);
    const std::size_t blocks = len / 8;

    for (std::size_t i = 0; i < blocks; ++i) {
        std::uint64_t v = 0;
        std::memcpy(&v, p, sizeof(v));
        h ^= fasthash_mix(v);
        h *= m;
        p += 8;
    }

    std::uint64_t v = 0;
    switch (len & 7) {
        case 7: v ^= static_cast<std::uint64_t>(p[6]) << 48; [[fallthrough]];
        case 6: v ^= static_cast<std::uint64_t>(p[5]) << 40; [[fallthrough]];
        case 5: v ^= static_cast<std::uint64_t>(p[4]) << 32; [[fallthrough]];
        case 4: v ^= static_cast<std::uint64_t>(p[3]) << 24; [[fallthrough]];
        case 3: v ^= static_cast<std::uint64_t>(p[2]) << 16; [[fallthrough]];
        case 2: v ^= static_cast<std::uint64_t>(p[1]) << 8;  [[fallthrough]];
        case 1:
            v ^= static_cast<std::uint64_t>(p[0]);
            h ^= fasthash_mix(v);
            h *= m;
            break;
        case 0:
            break;
    }

    return fasthash_mix(h);
}

// Fast 64-bit mixer for integer/scalar dict & set keys
inline std::uint64_t splitmix64(std::uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

} // namespace cppython
