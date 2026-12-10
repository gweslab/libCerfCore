#include "../vr41xx/vr4122_layout_cmu.h"

#include "vr4131_id.h"

namespace cerfcore {

namespace {

using Vr4131Cmu = Vr4122LayoutCmu<SocId::Vr4131>;

}

REGISTER_SERVICE_AS(Vr4131Cmu, Vr41xxCmu);

}
