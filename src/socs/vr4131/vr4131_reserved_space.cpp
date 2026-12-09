#include "../vr41xx/vr41xx_reserved_space_impl.h"
#include "vr4131_id.h"

#include <array>

namespace cerfcore {

namespace {

constexpr std::array<Vr41xxReservedRange, 2> kVr4131Reserved = {{
    {0x08000000u, 0x09FFFFFFu},
    {0x0E000000u, 0x0EFFFFFFu},
}};

using Vr4131ReservedSpace = Vr41xxReservedSpace<SocId::Vr4131, kVr4131Reserved>;

}

REGISTER_SERVICE_AS(Vr4131ReservedSpace, MipsReservedSpace);

}
