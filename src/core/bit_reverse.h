#pragma once

#include <cstdint>

namespace cerfcore {

constexpr uint32_t ReverseBits(uint32_t value, uint32_t width) {
    uint32_t reversed = 0;
    for (uint32_t bit = 0; bit < width; ++bit) reversed |= ((value >> bit) & 1u) << (width - 1u - bit);
    return reversed;
}

}
