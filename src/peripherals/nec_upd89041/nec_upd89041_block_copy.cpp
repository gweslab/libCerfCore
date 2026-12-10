#include "../casio_companion_graphics/casio_companion_block_copy.h"
#include "nec_upd89041_graphics_unit.h"

namespace cerfcore {

namespace {

using NecUpd89041BlockCopy = cerf_nec_upd89041_detail::NecUpd89041GraphicsUnit<CasioCompanionBlockCopy>;

}

REGISTER_SERVICE(NecUpd89041BlockCopy);

}
