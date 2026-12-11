#pragma once

#include "../../peripherals/msystems_docg4/doc_g4_nand_read.h"

namespace cerfcore::asus_galaxy {

inline constexpr size_t kSystemBytes = 0x02900000;
inline constexpr size_t kSectorBytes = 512;
inline constexpr size_t kSectorsPerBlock = DocG4NandRead::kRowsPerEraseBlock * DocG4NandRead::kSectorsPerRow;
inline constexpr size_t kReliableSectorsPerBlock = kSectorsPerBlock / 2;
inline constexpr size_t kSystemFirstBlock = 8;
inline constexpr size_t kReliableBlocks = 4;
inline constexpr size_t kReliableSectors = kReliableBlocks * kReliableSectorsPerBlock;

constexpr size_t SystemPhysicalSector(size_t lba) {
    const size_t row = DocG4NandRead::kSectorsPerRow;
    const size_t stripe = (lba / row) * (2 * row) + lba % row;
    return lba < kReliableSectors
        ? kSystemFirstBlock * kSectorsPerBlock + stripe
        : (kSystemFirstBlock + kReliableBlocks) * kSectorsPerBlock + lba - kReliableSectors;
}

}
