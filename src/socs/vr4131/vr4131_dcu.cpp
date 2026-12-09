#include "../vr41xx/vr4122_layout_dcu.h"

#include "vr4131_id.h"

namespace cerfcore {

namespace {

using Vr4131Dcu = Vr4122LayoutDcu<SocId::Vr4131>;

}

REGISTER_SERVICE(Vr4131Dcu);

}
