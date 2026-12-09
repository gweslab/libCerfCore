#include "../vr41xx/vr4122_layout_giu.h"

#include "vr4122_id.h"

namespace cerfcore {

namespace {

using Vr4122Giu = Vr4122LayoutGiu<SocId::Vr4122>;

}

REGISTER_SERVICE_AS(Vr4122Giu, Vr41xxGiu);

}
