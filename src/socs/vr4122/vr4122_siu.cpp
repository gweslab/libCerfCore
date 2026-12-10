#include "../vr41xx/vr4122_layout_siu.h"

#include "vr4122_id.h"

namespace cerfcore {

namespace {

using Vr4122Siu = Vr4122LayoutSiu<SocId::Vr4122>;

}

REGISTER_SERVICE(Vr4122Siu);

}
