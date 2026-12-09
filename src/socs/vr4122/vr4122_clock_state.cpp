#include "../vr41xx/vr41xx_div_mode_clock_state.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "vr4122_id.h"

namespace cerfcore {

namespace {

constexpr Vr41xxDivModeClockModel kModel{
    98u,
    {
        {23u, 3u, 0x0Du}, {20u, 3u, 0x0Du}, {18u, 3u, 0x0Du}, {14u, 4u, 0x1Du},
        {12u, 5u, 0x39u}, {11u, 5u, 0x38u}, {10u, 6u, 0x78u}, {0u, 0u, 0x00u},
    },
};
static_assert(Vr41xxDivModeRowsHaveConfigEc(kModel));

class Vr4122ClockState : public Vr41xxDivModeClockState {
public:
    using Vr41xxDivModeClockState::Vr41xxDivModeClockState;

    bool ShouldRegister() override { return emu_.Get<BoardContext>().GetSocId() == SocId::Vr4122; }

protected:
    const Vr41xxDivModeClockModel& Model() const override { return kModel; }
};

}

REGISTER_SERVICE_AS(Vr4122ClockState, Vr41xxDivModeClockState);

}
