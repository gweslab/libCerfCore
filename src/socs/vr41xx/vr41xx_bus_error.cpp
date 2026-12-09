#include "vr41xx_bus_error.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>
#include "../vr4101/vr4101_id.h"
#include "../vr4102/vr4102_id.h"
#include "../vr4111/vr4111_id.h"
#include "../vr4121/vr4121_id.h"
#include "vr41xx_icu.h"

#include <string_view>

namespace cerfcore {

REGISTER_SERVICE_AS(Vr41xxBusError, Vr41xxIllegalAccessRecorder);

namespace {

constexpr uint16_t kBerrst        = 1u << 0;
constexpr uint16_t kSysint1WrBerr = 1u << 10;

}

bool Vr41xxBusError::ShouldRegister() {
    const std::string_view soc = emu_.Get<BoardContext>().GetSocId();
    return soc == SocId::Vr4101 || soc == SocId::Vr4102 || soc == SocId::Vr4111 || soc == SocId::Vr4121;
}

void Vr41xxBusError::OnReady() {
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) {
        {
            std::lock_guard<std::mutex> lk(mtx_);
            berrst_ = false;
        }
        Publish(false);
    });
}

void Vr41xxBusError::Record(uint32_t, cerfengine::MipsAccess acc) {
    if (acc != cerfengine::MipsAccess::kWrite) return;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        berrst_ = true;
    }
    Publish(true);
}

uint16_t Vr41xxBusError::ReadStatus() {
    std::lock_guard<std::mutex> lk(mtx_);
    return static_cast<uint16_t>(berrst_ ? kBerrst : 0u);
}

void Vr41xxBusError::WriteStatus(uint16_t value) {
    bool level;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        if (value & kBerrst) berrst_ = false;
        level = berrst_;
    }
    Publish(level);
}

void Vr41xxBusError::SaveState(StateWriter& w) {
    std::lock_guard<std::mutex> lk(mtx_);
    w.Write<uint8_t>("berrst", berrst_ ? 1u : 0u);
}

void Vr41xxBusError::RestoreState(StateReader& r) {
    uint8_t v = 0;
    r.Read("berrst", v);
    std::lock_guard<std::mutex> lk(mtx_);
    berrst_ = v != 0;
}

void Vr41xxBusError::PostRestore() {
    bool level;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        level = berrst_;
    }
    Publish(level);
}

void Vr41xxBusError::Publish(bool level) {
    emu_.Get<Vr41xxIcu>().SetSysint1Source(kSysint1WrBerr, level);
}

}
