#include "../vr41xx/vr4122_layout_dsiu.h"

#include "vr4131_id.h"

namespace cerfcore {

namespace {

using Vr4131Dsiu = Vr4122LayoutDsiu<SocId::Vr4131>;

}

REGISTER_SERVICE(Vr4131Dsiu);

}
