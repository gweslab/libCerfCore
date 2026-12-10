#include "nec_upd89041_card_window.h"

namespace cerfcore {

namespace {

using NecUpd89041CardWindowLow = cerf_nec_upd89041_detail::NecUpd89041CardWindow<0x0A00C000u, 0x17F8u>;

}

REGISTER_SERVICE(NecUpd89041CardWindowLow);

}
