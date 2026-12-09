#include "casio_jx670_companion.h"

#include <cerfcore/boards/board_context.h>
#include "casio_jx670_eeprom.h"
#include "casio_jx670_family_id.h"
#include "casio_jx670_guest_writes.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/log.h>
#include <cerfcore/cpu/emulated_memory.h>
#include "../../peripherals/casio_companion_battery/casio_companion_battery.h"
#include "../../peripherals/peripheral_dispatcher.h"
#include "../../socs/vr41xx/vr41xx_giu.h"
#include "../casio_key_word.h"
#include <cerfcore/host/guest_deep_sleep.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

REGISTER_SERVICE(CasioJx670Companion);

namespace {

/* nk_main_kernel.exe sub_9F0389EC @0x9F0389EC */
constexpr uint32_t kOffCtrl8904 = 0x8904u;

/* nk_main_kernel.exe @0x9F03393C li $a0, 0xE01 = pins 0,9,10,11 -> @0x9F033948 sh ICU
   MGIUINTLREG 0xAF000094 and @0x9F0339C0 sh GIUINTENL 0xAF00014C ($a0 unclobbered
   between). @0x9F0339D0 sh $zero -> GIUINTTYPL 0xAF000150 = level; @0x9F0339D8 sh
   0x401 -> GIUINTALSELL 0xAF000154 = pin 0 high-active. */
constexpr int kCompanionGiuPin = 0;

/* nk_main_kernel.exe sub_9F03C140 @0x9F03C148, sub_9F03C104 @0x9F03C10C */
constexpr uint32_t kOffMboxCmd = 0x8900u;

/* nk_main_kernel.exe sub_9F032B60 @0x9F032C24, sub_9F03C104 @0x9F03C11C,
   sub_9F03C140 @0x9F03C158 */
constexpr uint32_t kOffMboxResp = 0x8910u;

/* nk_main_kernel.exe @0x9F033168/@0x9F0331AC (fold >>16 into the 0x2C2/0x2C1
   commands); wavedev.dll sub_F62520 (& 0x1D | 0x280). */
constexpr uint32_t kOffMboxResp2 = 0x890Cu;

/* bit0: nk_main_kernel.exe sub_9F03BF60 @0x9F03BF88, @0x9F033884 (ROMHDR ulRAMEnd);
   bit1: spimmc.dll sub_F71B5C @0xF71B5C, DSK_Init @0xF71E3A, pcmcia.dll sub_F817B8
   @0xF817B8; phonedb.net "Casio Cassiopeia EM-500" (MMC slot) */
constexpr uint32_t kOffVariantStrap = 0xA0E0u;
constexpr uint32_t kVariantStrap    = 0x3u;


constexpr uint32_t kOffRegA0DC    = 0xA0DCu;
constexpr uint32_t kRegA0DCBoot   = 0x0085u;
constexpr uint32_t kRegA0DCEnable = 0x0001u;
constexpr uint32_t kOffStatus1010 = 0x1010u;
constexpr uint32_t kOffSocketA00C = 0xA00Cu;

constexpr uint32_t kCtrl8904Written  = 0x001Bu;
constexpr uint32_t kCause8800Ack     = 0x0002u;
constexpr uint32_t kSibWritten[]     = {0x7FFu, 0x7Fu, ~0u, ~0u, ~0u};

/* nk_main_kernel.exe sub_9F08EE0C @0x9F08EE28 (lhu) + @0x9F08EE34 (sh &0xFDFF). */
constexpr uint32_t kOffIntCfg8404 = 0x8404u;

/* nk_main_kernel.exe @0x9F0332F0 (sw 2 after the PMUINTREG D4 ack),
   @0x9F0335A0-0x9F0335B4 / @0x9F03371C-0x9F033740 (lw; sw 2; bit0 -> RAM
   0xA0002520). */
constexpr uint32_t kOffCause8800 = 0x8800u;

constexpr uint32_t kOffSibRegsLo = 0x0900u;

/* nk_main_kernel.exe sub_9F034498 @0x9F0344AC-0x9F0344E4 (lw; ==0x77 guard;
   sw 1/0x11/0x71/0x77), power-down @0x9F038B5C (lw; andi 0x79; sw). */
constexpr uint32_t kOffPanelState904 = 0x0904u;

}  /* namespace */

bool CasioJx670Companion::ShouldRegister() {
    return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJx670;
}

void CasioJx670Companion::OnReady() {
    audio_.Init(emu_, [this] { UpdateIrqLine(); });
    codec_.Init(emu_, [this](bool on) { audio_.SetRateDoubler(on); });
    display_.Init(emu_);
    siu_ = &emu_.Get<CasioJx670Siu>();
    eeprom_.Init(emu_.Get<CasioJx670Eeprom>());
    touch_.Init(emu_, [this] { UpdateIrqLine(); },
                [this](const char* reason) { emu_.Get<Fatal>().Die("EM-500 companion touch: %s", reason); },
                [](int x, int y) { return CasioCompanionTouch::PanelPoint{x, y}; },
                [this](uint32_t command) {
                    return emu_.Get<CasioCompanionBattery>().CommandPortSample(command, a0c4_.BackupCellSelected());
                });
    keys_.Init(emu_.Get<CasioKeyWord>(), [this] { UpdateIrqLine(); });
    usb_.Init(emu_.Get<EmulatedMemory>(), [this] { UpdateIrqLine(); });
    emu_.Get<GuestDeepSleep>().RegisterUserWakeInput(
        [this] { keys_.LatchWake(CasioKeyWord::kPowerButton); });
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) {
        audio_.PowerOn();
        PowerOnRegisters();
        display_.PowerOnRegisters();
        touch_.PowerOnRegisters();
        eeprom_.PowerOnRegisters();
        if (!emu_.Get<GuestCpuReset>().DeliveredResetWasResume()) keys_.PowerOn();
    });
    emu_.Get<GuestCpuReset>().RegisterResetReleaseListener([this] { UpdateIrqLine(); });
    emu_.Get<PeripheralDispatcher>().Register(this);
}

void CasioJx670Companion::PowerOnRegisters() {
    mbox_cmd_ = ctrl8904_ = 0;
    reg_a0dc_ = 0;
    dock_pin_.PowerOn();
    latches_.PowerOn();
    eeprom_control_.PowerOn();
    intcfg8404_ = 0;
    socket_.PowerOnRegisters();
    codec_.PowerOnRegisters();
    for (uint32_t& v : sib_regs_) v = 0;
    interrupts_.PowerOn();
    a0c4_.PowerOn();
    gates_.PowerOn();
    usb_.PowerOn();
    comm_.PowerOn();
}

uint32_t CasioJx670Companion::RawSources() const {
    using Irq = CasioCompanionInterrupts;
    return (audio_.IrqPending() ? 1u << Irq::kSourceAudio : 0u) | (touch_.IrqPending() ? 1u << Irq::kSourceTouch : 0u) |
           (keys_.IrqPending() ? 1u << Irq::kSourceKeys : 0u) | (comm_.IrqPending() ? 1u << Irq::kSourceCommMode : 0u) |
           (dock_pin_.Interrupt() ? 1u << Irq::kSourcePins : 0u) | (usb_.IrqPending() ? 1u << Irq::kSourceUsb : 0u);
}

void CasioJx670Companion::SetSiuLevel(bool level) {
    comm_.SetModemLevel(level);
    UpdateIrqLine();
}

template <class Unit>
bool CasioJx670Companion::WriteUnit(Unit& unit, uint32_t off, uint32_t value) {
    switch (unit.Write(off, value)) {
        case CasioCompanionAccess::kNotMine:  return false;
        case CasioCompanionAccess::kHandled:  return true;
        case CasioCompanionAccess::kRejected: HaltUnsupportedAccess("EM-500 companion write", kBase + off, value);
    }
    return false;
}

template <class Unit>
bool CasioJx670Companion::WriteLineUnit(Unit& unit, uint32_t off, uint32_t value) {
    if (!WriteUnit(unit, off, value)) return false;
    UpdateIrqLine();
    return true;
}

uint8_t CasioJx670Companion::ReadByte(uint32_t addr) {
    if (siu_->Owns(addr)) return siu_->ReadByte(addr);
    const uint32_t off = addr - kBase;
    if (uint8_t v; display_.TryReadByte(off, v)) return v;
    HaltUnsupportedAccess("EM-500 companion ReadByte", addr, 0);
}

uint16_t CasioJx670Companion::ReadHalf(uint32_t addr) {
    if (siu_->Owns(addr)) return siu_->ReadHalf(addr);
    const uint32_t off = addr - kBase;
    if (uint16_t v; display_.TryReadHalf(off, v)) return v;
    if (uint32_t kv = 0; keys_.Read(off, kv) == CasioCompanionKeys::Access::kHandled) return static_cast<uint16_t>(kv);
    if (uint32_t iv = 0; CasioCompanionInterrupts::Owns(off)) {
        if (interrupts_.Read(off, RawSources(), iv) != CasioCompanionInterrupts::Access::kHandled)
            HaltUnsupportedAccess("EM-500 companion interrupt ReadHalf", addr, 0);
        return static_cast<uint16_t>(iv);
    }
    /* mailbox cmd 0x8900 bit9 (0x200) = busy; cdm.dll sub_EE15EC @0xEE1624
       busy-waits `while (*0x8900 & 0x200)`. Not-busy: command completes instantly
       (no sub-CPU), matching ReadWord 0x8900 = 0. */
    if (off == kOffMboxCmd) return 0u;
    /* mailbox response 0x8910: cdm.dll sub_EE15EC @0xEE1636 folds `~v1 & *0x8910`
       into the next 0x8900 command, never validates it (S13 closure); return 0,
       matching ReadWord 0x8910 = 0. */
    if (off == kOffMboxResp) return 0u;
    if (off == kOffIntCfg8404) return intcfg8404_;
    if (uint32_t cv = 0; comm_.Read(off, cv) == CasioCompanionCommMode::Access::kHandled)
        return static_cast<uint16_t>(cv);
    if (uint32_t lv = 0; latches_.ReadHalf(off, lv) == CasioCompanionSerialLatches::Access::kHandled)
        return static_cast<uint16_t>(lv);
    /* nk_main_kernel.exe @0x9F038904/@0x9F03890C/@0x9F038914 (lh x3, $t1
       overwritten untested, before cop0 0x22); xref-complete, no writer. */
    if (off == 0x0404u) return 0u;
    if (uint32_t av = 0; audio_.ReadHalf(off, av) == CasioCompanionAudio::Access::kHandled) return static_cast<uint16_t>(av);
    HaltUnsupportedAccess("EM-500 companion ReadHalf", addr, 0);
}

uint32_t CasioJx670Companion::ReadWord(uint32_t addr) {
    if (siu_->Owns(addr)) return siu_->ReadWord(addr);
    const uint32_t off = addr - kBase;
    if (uint32_t v; display_.TryReadWord(off, v)) return v;
    if (uint32_t lv = 0; latches_.ReadWord(off, lv) == CasioCompanionSerialLatches::Access::kHandled) return lv;
    if (uint32_t tv; touch_.TryReadWord(off, tv)) return tv;
    if (off == kOffCtrl8904) return ctrl8904_;
    if (off == kOffMboxCmd) return 0u;
    if (off == kOffMboxResp) return 0u;
    if (off == kOffMboxResp2) return 0u;
    if (off == kOffVariantStrap) return kVariantStrap;
    if (uint32_t sv; socket_.TryReadWord(off, sv)) return sv;
    if (off == kOffRegA0DC) return reg_a0dc_;
    if (off == kOffStatus1010) return 0u;
    if (uint32_t pv = 0; dock_pin_.Read(off, pv) == CasioCompanionSerialDockPin::Access::kHandled) return pv;
    if (uint32_t ev; eeprom_.TryReadWord(off, ev)) return ev;
    if (uint32_t ec = 0; eeprom_control_.Read(off, ec) == CasioCompanionEepromControl::Access::kHandled) return ec;
    if (uint32_t av = 0; audio_.ReadWord(off, av) == CasioCompanionAudio::Access::kHandled) return av;
    if (uint32_t cv; codec_.TryReadWord(off, cv)) return cv;
    if (uint32_t cm = 0; comm_.Read(off, cm) == CasioCompanionCommMode::Access::kHandled) return cm;
    if (off == kOffCause8800) return 0u;
    /* touch.dll loc_F91958 @0xF91A82 (0x304 & 0x18 acquire cause), @0xF91A38
       (0x304 & 1 pen-event cause -> ACK path @0xF91A3C resets median index). */
    if (off == kOffPanelState904) return sib_regs_[1];
    /* ddi.dll sub_FC838C @0xFC8394 RMW read-back (companion 0x0900). */
    if (off == kOffSibRegsLo) return sib_regs_[0];
    if (uint32_t iv = 0; interrupts_.Read(off, RawSources(), iv) == CasioCompanionInterrupts::Access::kHandled)
        return iv;
    if (uint32_t gv = 0; a0c4_.Read(off, gv) == CasioCompanionA0c4Registers::Access::kHandled) return gv;
    if (uint32_t cg = 0; gates_.Read(off, cg) == CasioCompanionClockGates::Access::kHandled) return cg;
    if (uint32_t uv = 0; usb_.Read(off, uv) == CasioCompanionUsbControl::Access::kHandled) return uv;
    HaltUnsupportedAccess("EM-500 companion ReadWord", addr, 0);
}

void CasioJx670Companion::WriteByte(uint32_t addr, uint8_t value) {
    if (siu_->Owns(addr)) {
        siu_->WriteByte(addr, value);
        return;
    }
    const uint32_t off = addr - kBase;
    if (display_.TryWriteByte(off, value)) return;
    HaltUnsupportedAccess("EM-500 companion WriteByte", addr, value);
}

void CasioJx670Companion::WriteHalf(uint32_t addr, uint16_t value) {
    if (siu_->Owns(addr)) {
        siu_->WriteHalf(addr, value);
        return;
    }
    const uint32_t off = addr - kBase;
    if (display_.TryWriteHalf(off, value)) return;
    if (keys_.Write(off, value) == CasioCompanionKeys::Access::kHandled) return;
    if (off == kOffCtrl8904 && SetsOnly(value, kCtrl8904Written)) { ctrl8904_ = value; return; }
    /* mailbox cmd 0x8900 write (cdm.dll sub_EE15EC @0xEE1648, bit9 busy set);
       stored, not processed (no sub-CPU, S13), as WriteReg 0x8900. */
    if (off == kOffMboxCmd) { mbox_cmd_ = value; return; }
    if (off == kOffIntCfg8404 && SetsOnly(value, intcfg8404_)) { intcfg8404_ = value; return; }
    if (WriteLineUnit(comm_, off, value)) return;
    if (latches_.WriteHalf(off, value) == CasioCompanionSerialLatches::Access::kHandled) return;
    if (audio_.WriteHalf(off, value) == CasioCompanionAudio::Access::kHandled) return;
    if (WriteLineUnit(interrupts_, off, value)) return;
    HaltUnsupportedAccess("EM-500 companion WriteHalf", addr, value);
}

void CasioJx670Companion::WriteWord(uint32_t addr, uint32_t value) {
    if (siu_->Owns(addr)) {
        siu_->WriteWord(addr, value);
        return;
    }
    const uint32_t off = addr - kBase;
    if (display_.TryWriteWord(off, value)) return;
    if (touch_.TryWriteWord(off, value)) return;
    if (eeprom_.TryWriteWord(off, value)) return;
    if (audio_.WriteWord(off, value) == CasioCompanionAudio::Access::kHandled) return;
    if (socket_.TryWriteWord(off, value)) return;
    if (latches_.WriteWord(off, value) == CasioCompanionSerialLatches::Access::kHandled) return;
    WriteReg(off, value);
}

void CasioJx670Companion::WriteReg(uint32_t off, uint32_t value) {
    if (codec_.TryWriteWord(off, value)) return;
    switch (off) {
        case kOffCtrl8904:
            if (!SetsOnly(value, kCtrl8904Written)) break;
            ctrl8904_ = value;
            return;
        case kOffRegA0DC:
            if (value != kRegA0DCBoot && value != (reg_a0dc_ & ~kRegA0DCEnable)) break;
            reg_a0dc_ = value;
            return;
        /* nk_main_kernel.exe @0x9F033174/@0x9F0331B8 (sw of the folded 0x2C2/0x2C1),
           sub_9F03C104 @0x9F03C120, sub_9F03C140 @0x9F03C160 (0x301/0x300). */
        case kOffMboxCmd: mbox_cmd_ = value; return;
        case kOffCause8800:
            if (value != kCause8800Ack) break;
            return;
        /* touch.dll loc_F91958 @0xF91B48/@0xF91BFE (0x304 |= 0x18 ack). */
        case 0x0900u: case 0x0904u: case 0x0908u: case 0x090Cu: case 0x0910u:
            if (!SetsOnly(value, kSibWritten[(off - kOffSibRegsLo) / 4u])) break;
            sib_regs_[(off - kOffSibRegsLo) / 4u] = value;
            return;
        default: break;
    }
    if (off == kOffSocketA00C && value == 0u) return;
    if (WriteLineUnit(comm_, off, value)) return;
    if (WriteLineUnit(dock_pin_, off, value)) return;
    if (WriteUnit(eeprom_control_, off, value)) return;
    switch (a0c4_.Write(off, value)) {
        case CasioCompanionA0c4Registers::Access::kNotMine:   break;
        case CasioCompanionA0c4Registers::Access::kHandled:   return;
        case CasioCompanionA0c4Registers::Access::kWarmReset:
            emu_.Get<GuestCpuReset>().WarmReset();
            return;
        case CasioCompanionA0c4Registers::Access::kRejected:  HaltUnsupportedAccess("EM-500 companion A0C4 write", kBase + off, value);
    }
    if (WriteUnit(gates_, off, value)) return;
    if (WriteLineUnit(usb_, off, value)) return;
    if (WriteLineUnit(interrupts_, off, value)) return;
    HaltUnsupportedAccess("EM-500 companion WriteWord", kBase + off, value);
}

void CasioJx670Companion::UpdateIrqLine() {
    std::lock_guard<std::mutex> lk(irq_mtx_);
    emu_.Get<Vr41xxGiu>().SetPinLevel(kCompanionGiuPin, interrupts_.Line(RawSources()));
}

void CasioJx670Companion::SaveState(StateWriter& w) {
    w.Write("mbox_cmd", mbox_cmd_);
    w.Write("ctrl8904", ctrl8904_);
    comm_.SaveState(w);
    keys_.SaveState(w);
    for (uint32_t v : sib_regs_) w.Write("sib_regs", v);
    interrupts_.SaveState(w);
    a0c4_.SaveState(w);
    gates_.SaveState(w);
    usb_.SaveState(w);
    dock_pin_.SaveState(w);
    w.Write("reg_a0dc", reg_a0dc_);
    socket_.SaveState(w);
    w.Write("intcfg8404", intcfg8404_);
    codec_.SaveState(w);
    eeprom_.SaveState(w);
    eeprom_control_.SaveState(w);
    audio_.SaveState(w);
    display_.SaveState(w);
    latches_.SaveState(w);
    siu_->SaveState(w);
    touch_.SaveState(w);
}

void CasioJx670Companion::RestoreState(StateReader& r) {
    r.Read("mbox_cmd", mbox_cmd_);
    r.Read("ctrl8904", ctrl8904_);
    comm_.RestoreState(r);
    keys_.RestoreState(r);
    for (uint32_t& v : sib_regs_) r.Read("sib_regs", v);
    interrupts_.RestoreState(r);
    a0c4_.RestoreState(r);
    gates_.RestoreState(r);
    usb_.RestoreState(r);
    dock_pin_.RestoreState(r);
    r.Read("reg_a0dc", reg_a0dc_);
    socket_.RestoreState(r);
    r.Read("intcfg8404", intcfg8404_);
    codec_.RestoreState(r);
    eeprom_.RestoreState(r);
    eeprom_control_.RestoreState(r);
    audio_.RestoreState(r);
    display_.RestoreState(r);
    latches_.RestoreState(r);
    siu_->RestoreState(r);
    touch_.RestoreState(r);
}

void CasioJx670Companion::PostRestore() {
    audio_.PostRestore();
    siu_->PostRestore();
    touch_.PostRestore();
    UpdateIrqLine();
}

}
