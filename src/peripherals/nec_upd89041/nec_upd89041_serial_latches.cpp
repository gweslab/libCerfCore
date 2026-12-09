#include "../casio_companion_siu/casio_companion_serial_latches.h"
#include "nec_upd89041_unit.h"

namespace cerfcore {

namespace {

using NecUpd89041SerialLatches =
    cerf_nec_upd89041_detail::NecUpd89041Unit<CasioCompanionSerialLatches, cerf_nec_upd89041_detail::UnitWidth::kPerWidth>;

}

REGISTER_SERVICE(NecUpd89041SerialLatches);

}
