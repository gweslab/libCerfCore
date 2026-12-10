#pragma once

#include <cstdint>

namespace cerfcore {

namespace vr41xx_bcu {

/* VR4102 UM 10.2.1-10.2.2 + 10.4.5, VR4111 UM 11.2.1-11.2.2 + 11.4.5, VR4121 UM 11.2.1-11.2.2
   + 11.4.5: ISAM/LCD (BCUCNTREG1 D13) = 0 and GMODE (BCUCNTREG2 D0) = 0 invert every data
   bit read or written through LCD space 0x0A000000-0x0AFFFFFF. */
constexpr uint32_t kOffCnt1     = 0x00u;
constexpr uint32_t kOffCnt2     = 0x02u;
constexpr uint16_t kCnt1IsamLcd = 0x2000u;
constexpr uint16_t kCnt2Gmode   = 0x0001u;
constexpr uint32_t kLcdSpaceBase = 0x0A000000u;
constexpr uint32_t kLcdSpaceEnd  = 0x0B000000u;
constexpr uint32_t kOffSpeed     = 0x0Au;
constexpr uint32_t kOffErrSt     = 0x0Cu;
constexpr uint16_t kErrStBerrst  = 0x0001u;
constexpr uint32_t kOffRevId     = 0x10u;
constexpr uint32_t kOffClkSpeed  = 0x14u;

constexpr const char* SpeedRfuEncoding(uint16_t speed) {
    if (((speed >> 12) & 0x3u) == 0x3u) return "BCUSPEEDREG write with the RFU WPROM 11";
    if (((speed >> 5) & 0x3u) == 0x3u) return "BCUSPEEDREG write with an RFU WISAA 11x";
    return nullptr;
}

constexpr const char* SpeedWriteRfuEncoding(uint32_t off, uint16_t value) {
    return off == kOffSpeed ? SpeedRfuEncoding(value) : nullptr;
}

constexpr uint16_t Dbus32OnlyWrite(uint16_t value, uint16_t stored, uint16_t dbus32_only, bool dbus32) {
    if (dbus32) return value;
    return static_cast<uint16_t>((value & ~dbus32_only) | (stored & dbus32_only));
}

constexpr bool ExtRomcsDefined(uint16_t value) {
    return ((value >> 12) & 0x3u) != 0x1u;
}

constexpr bool LtmodeDefined(uint16_t value) {
    const uint16_t ltmode = static_cast<uint16_t>((value >> 4) & 0x7u);
    return ltmode == 0x2u || ltmode == 0x3u;
}

constexpr bool SdramCntDefined(uint16_t value) {
    const uint16_t trc  = static_cast<uint16_t>((value >> 8) & 0xFu);
    const uint16_t tdal = static_cast<uint16_t>((value >> 4) & 0x7u);
    const uint16_t trcd = static_cast<uint16_t>(value & 0x7u);
    return trc >= 0x3u && trc <= 0x9u && tdal >= 0x2u && tdal <= 0x4u &&
           trcd >= 0x2u && trcd <= 0x4u;
}

}

}
