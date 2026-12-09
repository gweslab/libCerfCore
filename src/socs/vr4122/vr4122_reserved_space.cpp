#include "../vr41xx/vr41xx_reserved_space_impl.h"
#include "vr4122_id.h"

#include <array>

namespace cerfcore {

namespace {

constexpr std::array<Vr41xxReservedRange, 2> kVr4122Reserved = {{
    {0x08000000u, 0x09FFFFFFu},
    {0x0E000000u, 0x0EFFFFFFu},
}};

using Vr4122ReservedSpace = Vr41xxReservedSpace<SocId::Vr4122, kVr4122Reserved>;

}

REGISTER_SERVICE_AS(Vr4122ReservedSpace, MipsReservedSpace);

}
