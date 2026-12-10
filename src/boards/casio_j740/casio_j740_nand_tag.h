#pragma once

#include <cstdint>

namespace cerfcore::cerf::casio_j740_nand_tag {

inline constexpr uint32_t kDataBlocks = 1004u;
inline constexpr uint8_t  kAllocated  = 0x0Fu;
inline constexpr uint8_t  kFree       = 0xFFu;
inline constexpr uint32_t kNoLogical  = 0xFFFFFFFFu;

void Write(uint8_t* page, uint8_t state, uint32_t logical);
void WriteParity(uint8_t* page);
bool ReadAllocated(const uint8_t* page, uint32_t& logical);

}
