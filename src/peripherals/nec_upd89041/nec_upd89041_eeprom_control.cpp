#include "../casio_companion_eeprom/casio_companion_eeprom_control.h"
#include "nec_upd89041_unit.h"

namespace cerfcore {

namespace {

using NecUpd89041EepromControl = cerf_nec_upd89041_detail::NecUpd89041Unit<CasioCompanionEepromControl>;

}

REGISTER_SERVICE(NecUpd89041EepromControl);

}
