#include "../casio_companion_graphics/casio_companion_draw_engine.h"
#include "nec_upd89041_graphics_unit.h"

namespace cerfcore {

namespace {

using NecUpd89041DrawEngine = cerf_nec_upd89041_detail::NecUpd89041GraphicsUnit<CasioCompanionDrawEngine>;

}

REGISTER_SERVICE(NecUpd89041DrawEngine);

}
