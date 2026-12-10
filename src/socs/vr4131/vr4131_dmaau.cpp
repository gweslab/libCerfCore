#include "../vr41xx/vr4122_layout_dmaau.h"

#include "vr4131_id.h"

namespace cerfcore {

namespace {

using Vr4131Dmaau = Vr4122LayoutDmaau<SocId::Vr4131>;

}

REGISTER_SERVICE(Vr4131Dmaau);

}
