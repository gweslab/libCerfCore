#include "nec_upd89041_lcd.h"

#include "../../execution/engine_bridge.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/cpu/emulated_memory.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

REGISTER_SERVICE(NecUpd89041Lcd);

namespace {

using namespace cerf_nec_upd89041_detail;

constexpr uint32_t kFramePa       = 0x0A200000u;
constexpr uint32_t kPowerReg      = kLcdOffPower / 2u;
constexpr uint32_t kPanelSerialReg = kLcdOffPanelSerial / 2u;

}

void NecUpd89041Lcd::OnReady() {
    NecUpd89041Window::OnReady();
    board_ = &emu_.Get<NecUpd89041LcdBoard>();
    EmulatedMemory& memory = emu_.Get<EmulatedMemory>();
    memory.AddRegion(kFramePa, kFrameBytes, MemoryKind::kRam);
    frame_ = memory.TryTranslate(kFramePa);
    emu_.Get<EngineBridge>().Guest().SetDmaRegion(kFramePa, kFrameBytes);
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
        if (kind == ResetLineKind::Rtc) size_latch_.Reset();
    });
}

bool NecUpd89041Lcd::PanelOn() const {
    return (StoredReg(kPowerReg) & kLcdPowerBits) == kLcdPowerBits;
}

void NecUpd89041Lcd::BeforeStore(uint32_t i, uint16_t value) {
    if (i == kPanelSerialReg) board_->DrivePanelSerial(StoredReg(kPanelSerialReg), value);
}

void NecUpd89041Lcd::AfterStore(uint32_t i) {
    if (i == kPowerReg) size_latch_.PublishOnce(emu_, PanelOn());
}

void NecUpd89041Lcd::WriteHooked(uint32_t i, uint32_t addr, uint16_t value) {
    for (const LcdFixedWord& w : kLcdFixedWords) {
        if (w.off / 2u == i && w.value == value) return;
    }
    HaltUnsupportedAccess("WriteWord", addr, value);
}

void NecUpd89041Lcd::SaveState(StateWriter& w) {
    NecUpd89041Window::SaveState(w);
    board_->SaveState(w);
    size_latch_.SaveState(w);
}

void NecUpd89041Lcd::RestoreState(StateReader& r) {
    NecUpd89041Window::RestoreState(r);
    board_->RestoreState(r);
    size_latch_.RestoreState(r);
}

}
