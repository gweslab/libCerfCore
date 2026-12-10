#include "../vr41xx/vr4122_layout_rtc.h"

#include "vr4122_id.h"

namespace cerfcore {

namespace {

using Vr4122Rtc = Vr4122LayoutRtc<SocId::Vr4122>;

}

REGISTER_SERVICE_AS(Vr4122Rtc, Vr41xxRtc);

}
