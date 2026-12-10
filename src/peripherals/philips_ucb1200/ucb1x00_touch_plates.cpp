#include "ucb1x00_touch_plates.h"

#include <initializer_list>

namespace cerfcore {

namespace ucb1x00_plates {

PlatePin TsPin(uint16_t ts_cr, unsigned index) {
    if ((ts_cr & (1u << (index + 4u))) != 0u) return PlatePin::Grounded;
    if ((ts_cr & (1u << index)) != 0u) return PlatePin::Powered;
    return PlatePin::Floating;
}

Plate PlateOf(uint16_t ts_cr, unsigned minus_pin, unsigned plus_pin) {
    Plate p;
    for (const unsigned pin : {minus_pin, plus_pin}) {
        const PlatePin level = TsPin(ts_cr, pin);
        if (level == PlatePin::Powered)  ++p.powered;
        if (level == PlatePin::Grounded) ++p.grounded;
    }
    return p;
}

bool Biased(Plate p)   { return p.powered == 1u && p.grounded == 1u; }
bool Undriven(Plate p) { return p.powered == 0u && p.grounded == 0u; }

bool DrivesAcross(Plate from, Plate to) {
    return from.powered != 0u && from.grounded == 0u &&
           to.grounded == from.powered && to.powered == 0u;
}

}

}
