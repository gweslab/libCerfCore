#include "../vr41xx/vr4122_layout_dsiu.h"

#include "vr4122_id.h"

namespace cerfcore {

namespace {

using Vr4122Dsiu = Vr4122LayoutDsiu<SocId::Vr4122>;

}

REGISTER_SERVICE(Vr4122Dsiu);

}
