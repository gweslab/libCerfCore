#include "casio_j740_nk_stream.h"

#include <cerfcore/core/byte_order.h>

#include <algorithm>
#include <array>

namespace cerfcore::cerf::casio_j740_nk_stream {

namespace {

constexpr uint32_t kRingBytes   = 4096u;
constexpr uint32_t kRingMask    = kRingBytes - 1u;
constexpr uint32_t kRingStart   = 4078u;
constexpr uint32_t kMinMatch    = 3u;
constexpr uint32_t kMaxMatch    = 18u;
constexpr uint32_t kMaxDistance = kRingBytes - 1u;
constexpr uint32_t kItemsPerFlag = 8u;
constexpr uint32_t kHashBits    = 16u;
constexpr uint32_t kChainLimit  = 1024u;
constexpr int64_t  kNone        = -1;

uint32_t Hash(std::span<const uint8_t> in, size_t at) {
    return (le::U24(in.data(), at) * 2654435761u) >> (32u - kHashBits);
}

}

std::vector<uint8_t> Decode(std::span<const uint8_t> packed) {
    std::vector<uint8_t>             out;
    std::array<uint8_t, kRingBytes>  ring{};
    uint32_t                         r  = kRingStart;
    size_t                           in = 0;
    const auto emit = [&](uint8_t b) {
        out.push_back(b);
        ring[r] = b;
        r       = (r + 1u) & kRingMask;
    };
    while (in < packed.size()) {
        const uint8_t flags = packed[in++];
        for (uint32_t bit = 0; bit < kItemsPerFlag && in < packed.size(); ++bit) {
            if ((flags >> bit) & 1u) {
                emit(packed[in++]);
                continue;
            }
            if (in + 2u > packed.size()) return out;
            const uint32_t lo  = packed[in++];
            const uint32_t hi  = packed[in++];
            const uint32_t pos = lo | ((hi & 0xF0u) << 4);
            const uint32_t len = (hi & 0x0Fu) + kMinMatch;
            for (uint32_t k = 0; k < len; ++k) emit(ring[(pos + k) & kRingMask]);
        }
    }
    return out;
}

std::vector<uint8_t> Encode(std::span<const uint8_t> logical) {
    const size_t         n = logical.size();
    std::vector<uint8_t> packed;
    packed.reserve(n / 2u);
    std::vector<int64_t> head(size_t(1) << kHashBits, kNone);
    std::vector<int64_t> prev(n, kNone);
    size_t               indexed = 0;
    const auto index_to = [&](size_t end) {
        for (; indexed < end; ++indexed) {
            if (indexed + kMinMatch > n) continue;
            const uint32_t h = Hash(logical, indexed);
            prev[indexed]    = head[h];
            head[h]          = int64_t(indexed);
        }
    };

    size_t i = 0;
    while (i < n) {
        const size_t flag_at = packed.size();
        packed.push_back(0u);
        uint8_t flags = 0;
        for (uint32_t bit = 0; bit < kItemsPerFlag && i < n; ++bit) {
            index_to(i);
            uint32_t best_len = 0;
            size_t   best_src = 0;
            if (i + kMinMatch <= n) {
                const size_t max_len = std::min<size_t>(kMaxMatch, n - i);
                uint32_t     steps   = 0;
                for (int64_t cand = head[Hash(logical, i)]; cand != kNone && steps < kChainLimit;
                     cand = prev[size_t(cand)], ++steps) {
                    const size_t src = size_t(cand);
                    if (i - src > kMaxDistance) break;
                    uint32_t len = 0;
                    while (len < max_len && logical[src + len] == logical[i + len]) ++len;
                    if (len > best_len) {
                        best_len = len;
                        best_src = src;
                        if (len == max_len) break;
                    }
                }
            }
            if (best_len < kMinMatch) {
                flags = uint8_t(flags | (1u << bit));
                packed.push_back(logical[i]);
                ++i;
                continue;
            }
            const uint32_t pos = uint32_t(kRingStart + best_src) & kRingMask;
            packed.push_back(uint8_t(pos & 0xFFu));
            packed.push_back(uint8_t(((pos >> 4) & 0xF0u) | (best_len - kMinMatch)));
            i += best_len;
        }
        packed[flag_at] = flags;
    }
    return packed;
}

}
