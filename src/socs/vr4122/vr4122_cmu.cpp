#include "../vr41xx/vr4122_layout_cmu.h"

#include "vr4122_id.h"

namespace cerfcore {

namespace {

using Vr4122Cmu = Vr4122LayoutCmu<SocId::Vr4122>;

}

REGISTER_SERVICE_AS(Vr4122Cmu, Vr41xxCmu);

}
