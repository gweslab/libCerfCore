#include "doc_g4_bch.h"

#include <cstddef>

namespace cerfcore {

namespace {

constexpr uint64_t kBchGenerator = 0x14274B322A225B3;
constexpr uint64_t kBchTopBit = uint64_t{1} << 56;

uint8_t ReverseByte(uint8_t byte) {
    byte = static_cast<uint8_t>(((byte & 0x55) << 1) | ((byte & 0xAA) >> 1));
    byte = static_cast<uint8_t>(((byte & 0x33) << 2) | ((byte & 0xCC) >> 2));
    return static_cast<uint8_t>((byte << 4) | (byte >> 4));
}

}

DocG4BchParity ComputeDocG4BchParity(std::span<const uint8_t> data) {
    uint64_t remainder = 0;
    for (uint8_t byte : data) {
        remainder ^= uint64_t{ReverseByte(byte)} << 48;
        for (int bit = 0; bit < 8; ++bit) {
            remainder <<= 1;
            if ((remainder & kBchTopBit) != 0) remainder ^= kBchGenerator;
        }
    }

    DocG4BchParity parity;
    for (size_t index = parity.size(); index > 0; --index) {
        parity[index - 1] = ReverseByte(static_cast<uint8_t>(remainder));
        remainder >>= 8;
    }
    return parity;
}

}
