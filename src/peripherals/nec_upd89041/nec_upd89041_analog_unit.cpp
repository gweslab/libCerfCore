#include "nec_upd89041_analog_unit.h"

#include "../../core/board_parts.h"
#include "../casio_companion_battery/casio_companion_battery.h"
#include "../peripheral_dispatcher.h"
#include "nec_upd89041_a0c4.h"
#include "nec_upd89041_audio.h"
#include "nec_upd89041_interrupts.h"
#include "nec_upd89041_part_id.h"
#include "nec_upd89041_touch_board.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/socs/guest_cpu_reset.h>

namespace cerfcore {

REGISTER_SERVICE(NecUpd89041AnalogUnit);

namespace {

constexpr uint32_t kCompanionBase = 0x0A000000u;
constexpr uint32_t kBlockOffset   = 0x0300u;
constexpr uint32_t kBlockBytes    = 0x00F8u;

}

bool NecUpd89041AnalogUnit::ShouldRegister() { return emu_.Get<BoardParts>().Has(PartId::NecUpd89041); }

void NecUpd89041AnalogUnit::OnReady() {
    interrupts_ = &emu_.Get<NecUpd89041Interrupts>();
    touch_.Init(emu_, [this] { DriveSource(); },
                [this](const char* reason) { emu_.Get<Fatal>().Die("companion touch: %s", reason); },
                [panel = &emu_.Get<NecUpd89041TouchBoard>()](int x, int y) { return panel->PanelToAdc(x, y); },
                [this](uint32_t command) {
                    return emu_.Get<CasioCompanionBattery>().CommandPortSample(
                        command, emu_.Get<NecUpd89041A0c4>().BackupCellSelected());
                });
    codec_.Init(emu_, [this](bool on) { emu_.Get<NecUpd89041Audio>().SetRateDoubler(on); });
    emu_.Get<PeripheralDispatcher>().Register(this);
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
        if (kind != ResetLineKind::Rtc) return;
        touch_.PowerOnRegisters();
        codec_.PowerOnRegisters();
        DriveSource();
    });
}

uint32_t NecUpd89041AnalogUnit::MmioBase() const { return kCompanionBase + kBlockOffset; }
uint32_t NecUpd89041AnalogUnit::MmioSize() const { return kBlockBytes; }

uint32_t NecUpd89041AnalogUnit::ReadWord(uint32_t addr) {
    const uint32_t off   = addr - kCompanionBase;
    uint32_t       value = 0;
    if (touch_.TryReadWord(off, value) || codec_.TryReadWord(off, value)) return value;
    HaltUnsupportedAccess("companion analog unit ReadWord", addr, 0);
}

void NecUpd89041AnalogUnit::WriteWord(uint32_t addr, uint32_t value) {
    const uint32_t off = addr - kCompanionBase;
    if (touch_.TryWriteWord(off, value) || codec_.TryWriteWord(off, value)) return;
    HaltUnsupportedAccess("companion analog unit WriteWord", addr, value);
}

uint16_t NecUpd89041AnalogUnit::ReadHalf(uint32_t addr) {
    uint16_t value = 0;
    if (touch_.TryReadHalf(addr - kCompanionBase, value)) return value;
    HaltUnsupportedAccess("companion analog unit ReadHalf", addr, 0);
}

void NecUpd89041AnalogUnit::WriteHalf(uint32_t addr, uint16_t value) {
    if (touch_.TryWriteHalf(addr - kCompanionBase, value)) return;
    HaltUnsupportedAccess("companion analog unit WriteHalf", addr, value);
}

void NecUpd89041AnalogUnit::SaveState(StateWriter& w) {
    touch_.SaveState(w);
    codec_.SaveState(w);
}

void NecUpd89041AnalogUnit::RestoreState(StateReader& r) {
    touch_.RestoreState(r);
    codec_.RestoreState(r);
}

void NecUpd89041AnalogUnit::PostRestore() {
    touch_.PostRestore();
    DriveSource();
}

void NecUpd89041AnalogUnit::DriveSource() {
    interrupts_->PublishSource(CasioCompanionInterrupts::kSourceTouch, [this] { return touch_.IrqPending(); });
}

}
