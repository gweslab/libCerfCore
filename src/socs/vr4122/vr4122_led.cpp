#include "../vr41xx/vr4122_layout_led.h"

#include "vr4122_id.h"

namespace cerfcore {

namespace {

using Vr4122Led = Vr4122LayoutLed<SocId::Vr4122, false, false, false>;

}

REGISTER_SERVICE(Vr4122Led);

}
