#include "nec_upd89041_strap_word.h"

namespace cerfcore {

namespace {

using NecUpd89041BoardIdWord =
    cerf_nec_upd89041_detail::NecUpd89041StrapWord<0x0A00A0C0u, &NecUpd89041StrapBoard::BoardId>;

}

REGISTER_SERVICE(NecUpd89041BoardIdWord);

}
