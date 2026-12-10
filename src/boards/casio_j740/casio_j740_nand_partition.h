#pragma once

#include <cstdint>

namespace cerfcore::cerf::casio_j740_nand_partition {

inline constexpr uint32_t kSectorBytes     = 512u;
inline constexpr uint32_t kSplPartition    = 1u;
inline constexpr uint32_t kKernelPartition = 2u;

bool Find(const uint8_t* table, uint32_t index, uint32_t& start, uint32_t& count);

}
