#include "casio_j740_nand_manifest.h"

#include "casio_j740_nand_partition.h"
#include "casio_j740_nand_tag.h"
#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/crc32.h>

#include <algorithm>
#include <cstring>

namespace cerfcore::cerf::casio_j740_nand_manifest {

namespace {

namespace partition = casio_j740_nand_partition;

constexpr uint8_t  kMagic[]             = {'G', 'Z', 'N', 'A', 'N', 'D', '1', 0};
constexpr uint8_t  kLinuxTag[]          = {'L', 'I', 'N', 'U', 'X', '1', 0, 0};
constexpr uint32_t kVersionOff          = 0x08u;
constexpr uint32_t kBootBlocksOff       = 0x0Cu;
constexpr uint32_t kArenaBlocksOff      = 0x10u;
constexpr uint32_t kDataBlocksOff       = 0x14u;
constexpr uint32_t kQuarantinedCountOff = 0x18u;
constexpr uint32_t kOsTagOff            = 0xBCu;
constexpr uint32_t kCrcOff              = 0x1FCu;
constexpr uint32_t kVersion             = 1u;
constexpr uint32_t kArenaBlocks         = casio_j740_nand_tag::kDataBlocks - kBootBlocks;
constexpr uint32_t kNoQuarantinedBlocks = 0u;

bool PartitionHolds(std::span<const uint8_t> image, uint32_t index, std::span<const uint8_t> pattern) {
    uint32_t start = 0;
    uint32_t count = 0;
    if (image.size() < partition::kSectorBytes || !partition::Find(image.data(), index, start, count)) return false;
    const uint64_t begin = uint64_t(start) * partition::kSectorBytes;
    const uint64_t end   = begin + uint64_t(count) * partition::kSectorBytes;
    if (end > image.size()) return false;
    const auto first = image.begin() + std::ptrdiff_t(begin);
    const auto last  = image.begin() + std::ptrdiff_t(end);
    return std::search(first, last, pattern.begin(), pattern.end()) != last;
}

}

bool Required(std::span<const uint8_t> image) { return PartitionHolds(image, partition::kSplPartition, kMagic); }

void Write(uint8_t* sector, std::span<const uint8_t> image) {
    std::memset(sector, 0, partition::kSectorBytes);
    std::memcpy(sector, kMagic, sizeof(kMagic));
    le::Put32(sector + kVersionOff, kVersion);
    le::Put32(sector + kBootBlocksOff, kBootBlocks);
    le::Put32(sector + kArenaBlocksOff, kArenaBlocks);
    le::Put32(sector + kDataBlocksOff, casio_j740_nand_tag::kDataBlocks);
    le::Put32(sector + kQuarantinedCountOff, kNoQuarantinedBlocks);
    if (PartitionHolds(image, partition::kKernelPartition, kLinuxTag))
        std::memcpy(sector + kOsTagOff, kLinuxTag, sizeof(kLinuxTag));
    le::Put32(sector + kCrcOff, Crc32::Update(0u, sector, kCrcOff));
}

}
