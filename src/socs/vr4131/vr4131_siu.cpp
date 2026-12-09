#include "../vr41xx/vr4122_layout_siu.h"

#include "vr4131_id.h"

namespace cerfcore {

namespace {

using Vr4131Siu = Vr4122LayoutSiu<SocId::Vr4131>;

}

REGISTER_SERVICE(Vr4131Siu);

}
