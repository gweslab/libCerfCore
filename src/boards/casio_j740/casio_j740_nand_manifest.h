#pragma once

#include <cstdint>
#include <span>

namespace cerfcore::cerf::casio_j740_nand_manifest {

inline constexpr uint32_t kBootBlocks = 320u;

bool Required(std::span<const uint8_t> image);
void Write(uint8_t* sector, std::span<const uint8_t> image);

}
