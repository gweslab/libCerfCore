#pragma once

#include "vr41xx_led_impl.h"

#include <string_view>

namespace cerfcore {

template <const std::string_view& Soc, bool kByteWrites, bool kWordAccess, bool kHltcCounter>
using Vr4122LayoutLed = cerf_vr41xx_led_detail::Vr41xxLedBase<Soc, 0x0F000180u, Vr41xxRtcxDomain::Peripheral,
                                                              kByteWrites, kWordAccess, kHltcCounter>;

}
