#include "../../socs/vr41xx/vr41xx_clock_strap.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "casio_jx530_family_id.h"

namespace cerfcore {

namespace {

class CasioJx530ClockStrap : public Vr41xxClockStrap {
public:
    using Vr41xxClockStrap::Vr41xxClockStrap;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJx530;
    }

    uint32_t Clksel() const override { return 0x4u; }
};

}

REGISTER_SERVICE_AS(CasioJx530ClockStrap, Vr41xxClockStrap);

}
