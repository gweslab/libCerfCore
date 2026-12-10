#include "casio_jx530_interrupts.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>
#include "../../core/board_parts.h"
#include "../../socs/vr41xx/vr41xx_giu.h"
#include "casio_jx530_lcd_controller_part_id.h"

namespace cerfcore {

REGISTER_SERVICE(CasioJx530Interrupts);

namespace {

constexpr uint32_t kOffStatus         = 0x004u;
constexpr uint32_t kOffMaster         = 0x008u;
constexpr uint32_t kOffReg10          = 0x010u;
constexpr uint32_t kOffEnableSwitched = 0x014u;
constexpr uint32_t kOffEnableEnded    = 0x018u;

constexpr uint16_t kMasterOn        = 0x0001u;
constexpr uint16_t kEnableOn        = 0x0001u;
constexpr uint16_t kEnableBits      = 0x0011u;
constexpr uint16_t kStatusSwitched  = 0x0002u;
constexpr uint16_t kStatusEnded     = 0x0004u;
constexpr int      kRequestGiuPin   = 12;

}

bool CasioJx530Interrupts::ShouldRegister() {
    return emu_.Get<BoardParts>().Has(PartId::CasioJx530LcdController);
}

void CasioJx530Interrupts::OnReady() {
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) { Reset(); });
    Drive();
}

bool CasioJx530Interrupts::ReadWord(uint32_t off, uint32_t& value) const {
    if (off != kOffStatus) return false;
    value = Status();
    return true;
}

bool CasioJx530Interrupts::Write(uint32_t off, uint32_t value) {
    switch (off) {
    case kOffMaster:
        if ((value & ~static_cast<uint32_t>(kMasterOn)) != 0u) return false;
        master_ = static_cast<uint16_t>(value);
        break;
    case kOffReg10:
        if (value != 0u) return false;
        break;
    case kOffEnableSwitched:
        if ((value & ~static_cast<uint32_t>(kEnableBits)) != 0u) return false;
        enable_switched_ = static_cast<uint16_t>(value);
        break;
    case kOffEnableEnded:
        if ((value & ~static_cast<uint32_t>(kEnableBits)) != 0u) return false;
        enable_ended_ = static_cast<uint16_t>(value);
        break;
    default:
        return false;
    }
    Drive();
    return true;
}

void CasioJx530Interrupts::SetAudioLines(bool switched, bool ended) {
    switched_ = switched;
    ended_    = ended;
    Drive();
}

uint16_t CasioJx530Interrupts::Status() const {
    uint16_t status = 0u;
    if (switched_ && (enable_switched_ & kEnableOn) != 0u) status = static_cast<uint16_t>(status | kStatusSwitched);
    if (ended_ && (enable_ended_ & kEnableOn) != 0u) status = static_cast<uint16_t>(status | kStatusEnded);
    return status;
}

void CasioJx530Interrupts::Drive() {
    emu_.Get<Vr41xxGiu>().SetPinLevel(kRequestGiuPin, (master_ & kMasterOn) != 0u && Status() != 0u);
}

void CasioJx530Interrupts::Reset() {
    master_          = 0u;
    enable_switched_ = 0u;
    enable_ended_    = 0u;
    Drive();
}

void CasioJx530Interrupts::SaveState(StateWriter& w) const {
    w.Write("intc_master", master_);
    w.Write("intc_enable_switched", enable_switched_);
    w.Write("intc_enable_ended", enable_ended_);
    w.Write("intc_switched", switched_);
    w.Write("intc_ended", ended_);
}

void CasioJx530Interrupts::RestoreState(StateReader& r) {
    r.Read("intc_master", master_);
    r.Read("intc_enable_switched", enable_switched_);
    r.Read("intc_enable_ended", enable_ended_);
    r.Read("intc_switched", switched_);
    r.Read("intc_ended", ended_);
}

}
