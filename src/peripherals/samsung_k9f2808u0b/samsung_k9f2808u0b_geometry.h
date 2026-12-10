#pragma once

#include "../nand/small_page_nand_flash.h"

#include <cstdint>

namespace cerfcore {

inline constexpr uint8_t kSamsungK9f2808u0bId[] = {0xECu, 0x73u};

inline constexpr SmallPageNandGeometry kSamsungK9f2808u0bGeometry = {
    1024u, 2u, kSamsungK9f2808u0bId, sizeof(kSamsungK9f2808u0bId), false, true,
};

}
