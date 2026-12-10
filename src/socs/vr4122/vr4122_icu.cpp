#include "../vr41xx/vr4122_layout_icu.h"

#include "vr4122_id.h"

namespace cerfcore {

namespace {

using Vr4122Icu = Vr4122LayoutIcu<SocId::Vr4122>;

}

REGISTER_SERVICE_AS(Vr4122Icu, Vr41xxIcu);

}
