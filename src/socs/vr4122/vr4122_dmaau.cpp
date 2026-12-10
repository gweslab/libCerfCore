#include "../vr41xx/vr4122_layout_dmaau.h"

#include "vr4122_id.h"

namespace cerfcore {

namespace {

using Vr4122Dmaau = Vr4122LayoutDmaau<SocId::Vr4122>;

}

REGISTER_SERVICE(Vr4122Dmaau);

}
