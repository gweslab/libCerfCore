#include "vr41xx_div_mode_clock_state.h"

#include <cerfcore/core/cerf_emulator.h>
#include "../../cpu/mips/mips_core_clock.h"
#include "vr41xx_clock_strap.h"

namespace cerfcore {

namespace {

constexpr uint16_t kTclkDivWritable = 0x0107u;
constexpr uint16_t kVtDivMask = 0x7u;
constexpr uint16_t kTDivShift = 8u;
constexpr uint64_t kTClockPerMasterOut = 4u;

}

void Vr41xxDivModeClockState::OnReady() {
    Vr41xxClockState::OnReady();
    const Vr41xxDivModeClkselRow& row = emu_.Get<Vr41xxClockStrap>().StrapRow(Model().rows);
    clksp_       = row.clksp;
    strap_vtdiv_ = row.vtdiv;
    vtdiv_modes_ = row.vtdiv_modes;
}

const char* Vr41xxDivModeClockState::RejectedPending(uint16_t value) const {
    if ((value & ~kTclkDivWritable) != 0u) return "PMUTCLKDIVREG WriteHalf sets a write-0 RFU bit";
    if (((vtdiv_modes_ >> (value & kVtDivMask)) & 1u) == 0u) {
        return "PMUTCLKDIVREG WriteHalf with a VTDIV this CLKSEL does not allow";
    }
    return nullptr;
}

uint16_t Vr41xxDivModeClockState::VtDivMode() const {
    const uint16_t vtdiv = Active() & kVtDivMask;
    return vtdiv != 0u ? vtdiv : strap_vtdiv_;
}

uint16_t Vr41xxDivModeClockState::TDivMode() const {
    if ((Active() & kVtDivMask) == 0u) return 0u;
    return static_cast<uint16_t>((Active() >> kTDivShift) & 1u);
}

uint16_t Vr41xxDivModeClockState::ClkSpeedReg() const {
    return static_cast<uint16_t>((TDivMode() << 12) | (VtDivMode() << 8) | clksp_);
}

GuestCycleClock::Rate Vr41xxDivModeClockState::ResetRate() const {
    return GuestCycleClock::Rate{kVr41xxClkxHz * Model().pclock_mult, clksp_};
}

uint64_t Vr41xxDivModeClockState::CyclesPerCountTick() const {
    const uint64_t tclk_per_vtclk = TDivMode() != 0u ? 4u : 2u;
    return uint64_t{VtDivMode()} * tclk_per_vtclk * kTClockPerMasterOut;
}

uint64_t Vr41xxDivModeClockState::CyclesPerTclkCounterTick() const {
    return VtDivMode();
}

uint32_t Vr41xxDivModeClockState::ConfigEc() const { return kVr41xxConfigEcOfVtdiv[VtDivMode()]; }

void Vr41xxDivModeClockState::ActiveRestored() { emu_.Get<MipsCoreClock>().CountRateRestored(); }

}
