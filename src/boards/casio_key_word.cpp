#include "casio_key_word.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/state/hibernation.h>
#include "../socs/vr41xx/vr41xx_pmu.h"
#include "casio_j740/casio_j740_family_id.h"
#include "casio_jx530/casio_jx530_family_id.h"
#include "casio_jx670/casio_jx670_family_id.h"

#include <utility>

namespace cerfcore {

REGISTER_SERVICE(CasioKeyWord);

bool CasioKeyWord::ShouldRegister() {
    const auto f = emu_.Get<BoardContext>().GetBoardFamilyId();
    return f == BoardFamilyId::CasioJx670 || f == BoardFamilyId::CasioJx530 || f == BoardFamilyId::CasioJ740;
}

void CasioKeyWord::OnReady() {
    emu_.Get<Hibernation>().RegisterPostRestoreListener([this] { ReleaseAll(); });
}

void CasioKeyWord::SetHeld(uint16_t bits, bool down) {
    uint16_t pressed = 0u;
    if (down) {
        pressed = static_cast<uint16_t>(bits & ~held_.fetch_or(bits, std::memory_order_acq_rel));
    } else {
        held_.fetch_and(static_cast<uint16_t>(~bits), std::memory_order_acq_rel);
    }
    press_listeners_.Call(pressed);
    PublishPowerLine();
}

void CasioKeyWord::RegisterPressListener(std::function<void(uint16_t pressed)> fn) {
    press_listeners_.Add(std::move(fn));
}

void CasioKeyWord::SetLaunchWake(bool asserted) {
    {
        std::lock_guard<std::mutex> lk(power_mtx_);
        launch_wake_ = asserted;
    }
    PublishPowerLine();
}

void CasioKeyWord::ReleaseAll() {
    held_.store(0u, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lk(power_mtx_);
        launch_wake_ = false;
        power_line_  = false;
    }
    press_listeners_.Call(0u);
}

void CasioKeyWord::PublishPowerLine() {
    std::lock_guard<std::mutex> lk(power_mtx_);
    const bool line = launch_wake_ || (Held() & kPowerButton) != 0u;
    if (line == power_line_) return;
    power_line_ = line;
    emu_.Get<Vr41xxPmu>().SetPowerSwitch(line);
}

}
