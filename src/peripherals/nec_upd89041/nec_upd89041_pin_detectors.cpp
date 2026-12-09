#include "nec_upd89041_pin_detectors.h"

namespace cerfcore {

REGISTER_SERVICE(NecUpd89041PinDetectors);

void NecUpd89041PinDetectors::SetPinLevel(uint32_t pin, bool high) {
    unit_.SetPinLevel(pin, high);
    Changed();
}

}
