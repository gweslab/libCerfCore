#include "casio_j740_nand_partition.h"

#include <cerfcore/core/byte_order.h>

namespace cerfcore::cerf::casio_j740_nand_partition {

namespace {

constexpr uint32_t kEntryBytes = 16u;
constexpr uint32_t kStartOff   = 8u;
constexpr uint32_t kCountOff   = 12u;
constexpr uint32_t kNoValue    = 0xFFFFFFFFu;

}

bool Find(const uint8_t* table, uint32_t index, uint32_t& start, uint32_t& count) {
    const uint32_t entry = index * kEntryBytes;
    start = le::U32(table, entry + kStartOff);
    count = le::U32(table, entry + kCountOff);
    return start != kNoValue && count != kNoValue && count != 0u;
}

}
