#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace cerfcore::cerf::casio_j740_nk_stream {

std::vector<uint8_t> Decode(std::span<const uint8_t> packed);
std::vector<uint8_t> Encode(std::span<const uint8_t> logical);

}
