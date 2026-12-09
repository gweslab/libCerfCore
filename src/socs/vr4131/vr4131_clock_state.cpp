#include "../vr41xx/vr41xx_div_mode_clock_state.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "vr4131_id.h"

namespace cerfcore {

namespace {

constexpr Vr41xxDivModeClockModel kModel{
    108u,
    {
        {0u, 0u, 0x00u}, {20u, 3u, 0x0Du}, {15u, 4u, 0x3Du}, {13u, 5u, 0x3Du},
        {12u, 5u, 0x7Du}, {11u, 6u, 0x7Du}, {10u, 6u, 0x7Du}, {0u, 0u, 0x00u},
    },
};
static_assert(Vr41xxDivModeRowsHaveConfigEc(kModel));

class Vr4131ClockState : public Vr41xxDivModeClockState {
public:
    using Vr41xxDivModeClockState::Vr41xxDivModeClockState;

    bool ShouldRegister() override { return emu_.Get<BoardContext>().GetSocId() == SocId::Vr4131; }

protected:
    const Vr41xxDivModeClockModel& Model() const override { return kModel; }
};

}

REGISTER_SERVICE_AS(Vr4131ClockState, Vr41xxDivModeClockState);

}
