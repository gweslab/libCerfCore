#include "../vr41xx/vr4122_layout_icu.h"

#include "vr4131_id.h"

namespace cerfcore {

namespace {

using Vr4131Icu = Vr4122LayoutIcu<SocId::Vr4131>;

}

REGISTER_SERVICE_AS(Vr4131Icu, Vr41xxIcu);

}
