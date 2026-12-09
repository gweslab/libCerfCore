#include "../vr41xx/vr4122_layout_led.h"
#include "../vr41xx/vr41xx_wide_access.h"

#include "vr4131_id.h"

namespace cerfcore {

namespace {

using Vr4131Led = Vr41xxDwordAsHalves<Vr4122LayoutLed<SocId::Vr4131, true, true, true>>;

}

REGISTER_SERVICE(Vr4131Led);

}
