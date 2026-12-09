#pragma once

#include <cstdint>

namespace cerfcore {

namespace ucb1x00_plates {

enum class PlatePin { Floating, Powered, Grounded };

inline constexpr unsigned kPinTsmx = 0;
inline constexpr unsigned kPinTspx = 1;
inline constexpr unsigned kPinTsmy = 2;
inline constexpr unsigned kPinTspy = 3;

struct Plate {
    unsigned powered  = 0;
    unsigned grounded = 0;
};

PlatePin TsPin(uint16_t ts_cr, unsigned index);
Plate    PlateOf(uint16_t ts_cr, unsigned minus_pin, unsigned plus_pin);
bool     Biased(Plate p);
bool     Undriven(Plate p);
bool     DrivesAcross(Plate from, Plate to);

}

}
