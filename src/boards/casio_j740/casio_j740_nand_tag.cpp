#include "casio_j740_nand_tag.h"

#include "../../peripherals/nand/small_page_nand_flash.h"
#include "../../peripherals/nec_upd89041/nec_upd89041_nand_ecc.h"
#include <cerfcore/core/byte_order.h>

namespace cerfcore::cerf::casio_j740_nand_tag {

namespace {

constexpr uint32_t kMagicOff   = 512u;
constexpr uint32_t kStateOff   = 514u;
constexpr uint32_t kPadOff     = 515u;
constexpr uint32_t kLogicalOff = 516u;
constexpr uint32_t kParityOff  = NecUpd89041NandEcc::kCoveredBytes;
constexpr uint16_t kMagic      = 0x55AAu;

}

void Write(uint8_t* page, uint8_t state, uint32_t logical) {
    le::Put16(page + kMagicOff, kMagic);
    page[kStateOff] = state;
    page[kPadOff]   = SmallPageNandStore::kErased;
    le::Put32(page + kLogicalOff, logical);
    WriteParity(page);
}

void WriteParity(uint8_t* page) { NecUpd89041NandEcc::Parity(page, page + kParityOff); }

bool ReadAllocated(const uint8_t* page, uint32_t& logical) {
    logical = le::U32(page, kLogicalOff);
    return le::U16(page, kMagicOff) == kMagic && page[kStateOff] == kAllocated && logical != kNoLogical;
}

}
