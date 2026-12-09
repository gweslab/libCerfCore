#include "nec_upd89041_card_window.h"

namespace cerfcore {

namespace {

using NecUpd89041CardWindowHigh = cerf_nec_upd89041_detail::NecUpd89041CardWindow<0x0A00D800u, 0x1800u>;

}

REGISTER_SERVICE(NecUpd89041CardWindowHigh);

}
