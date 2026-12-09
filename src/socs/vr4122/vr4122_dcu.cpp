#include "../vr41xx/vr4122_layout_dcu.h"

#include "vr4122_id.h"

namespace cerfcore {

namespace {

using Vr4122Dcu = Vr4122LayoutDcu<SocId::Vr4122>;

}

REGISTER_SERVICE(Vr4122Dcu);

}
