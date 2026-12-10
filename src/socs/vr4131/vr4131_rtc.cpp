#include "../vr41xx/vr4122_layout_rtc.h"
#include "../vr41xx/vr41xx_wide_access.h"

#include "vr4131_id.h"

namespace cerfcore {

namespace {

using Vr4131Rtc = Vr41xxWideAsHalves<Vr4122LayoutRtc<SocId::Vr4131>>;

}

REGISTER_SERVICE_AS(Vr4131Rtc, Vr41xxRtc);

}
