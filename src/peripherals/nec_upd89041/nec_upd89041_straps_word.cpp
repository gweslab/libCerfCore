#include "nec_upd89041_strap_word.h"

namespace cerfcore {

namespace {

using NecUpd89041StrapsWord =
    cerf_nec_upd89041_detail::NecUpd89041StrapWord<0x0A00A0E0u, &NecUpd89041StrapBoard::Straps>;

}

REGISTER_SERVICE(NecUpd89041StrapsWord);

}
