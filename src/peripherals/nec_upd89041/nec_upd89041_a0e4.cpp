#include "nec_upd89041_window.h"

namespace cerfcore {

namespace {

using namespace cerf_nec_upd89041_detail;

constexpr uint32_t kOffA0e4      = 0x00u;
constexpr uint32_t kOffA0e8      = 0x04u;
constexpr uint16_t kA0e4Writable = 0x000Fu;
constexpr uint16_t kA0e8Writable = 0x001Fu;

constexpr RegWindowModel A0e4Model() {
    RegWindowModel m = WordWindow(0x0A00A0E4u, 0x8u);
    SetWord(m, kOffA0e4, ReadKind::kFatal, WriteKind::kStored);
    m.reg[kOffA0e4 / 2u].wmask        = kA0e4Writable;
    m.reg[kOffA0e4 / 2u].fatal_on_set = static_cast<uint16_t>(~kA0e4Writable);
    SetWord(m, kOffA0e8, ReadKind::kFatal, WriteKind::kStored);
    m.reg[kOffA0e8 / 2u].wmask        = kA0e8Writable;
    m.reg[kOffA0e8 / 2u].fatal_on_set = static_cast<uint16_t>(~kA0e8Writable);
    return m;
}

constexpr RegWindowModel kA0e4Model = A0e4Model();

using NecUpd89041A0e4 = NecUpd89041Window<kA0e4Model>;

}

REGISTER_SERVICE(NecUpd89041A0e4);

}
