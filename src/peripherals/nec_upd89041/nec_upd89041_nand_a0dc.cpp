#include "nec_upd89041_window.h"

namespace cerfcore {

namespace {

using namespace cerf_nec_upd89041_detail;

constexpr uint16_t kReadBack = 0x007Fu;
constexpr uint16_t kAccepted = 0x00FFu;

constexpr RegWindowModel NandA0dcModel() {
    RegWindowModel m = WordWindow(0x0A00A0DCu, 0x4u);
    SetWord(m, 0x00u, ReadKind::kStored, WriteKind::kStored);
    m.reg[0].wmask        = kReadBack;
    m.reg[0].fatal_on_set = static_cast<uint16_t>(~kAccepted);
    return m;
}

constexpr RegWindowModel kNandA0dcModel = NandA0dcModel();

using NecUpd89041NandA0dc = NecUpd89041Window<kNandA0dcModel>;

}

REGISTER_SERVICE(NecUpd89041NandA0dc);

}
