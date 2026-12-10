#include "casio_companion_pc_card.h"

#include "casio_companion_asic_board.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/machine_object_tree.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>
#include "../../boards/casio_jx530/casio_jx530_pcmcia_controller_part_id.h"
#include "../../boards/casio_tomcat/casio_tomcat_pcmcia_controller_part_id.h"
#include "../../core/board_parts.h"
#include "../../socs/vr41xx/vr41xx_giu.h"
#include "../pcmcia/pcmcia_auto_insert.h"
#include "../peripheral_dispatcher.h"

namespace cerfcore {

namespace {

constexpr char kCfSlotId[]    = "cf_slot";
constexpr char kCfSlotLabel[] = "CompactFlash slot";

constexpr uint32_t kWindowBase = 0x1400E000u;
constexpr uint32_t kWindowSize = 0x800u;

}

CasioCompanionPcCard::CasioCompanionPcCard(CerfEmulator& emu)
    : Peripheral(emu), slot0_(emu, *this, {kCfSlotId, kCfSlotLabel}) {}

bool CasioCompanionPcCard::ShouldRegister() {
    const BoardParts& parts = emu_.Get<BoardParts>();
    return parts.Has(PartId::CasioTomcatPcmciaController) || parts.Has(PartId::CasioJx530PcmciaController);
}

void CasioCompanionPcCard::OnReady() {
    emu_.Get<PeripheralDispatcher>().Register(this);
    emu_.Get<MachineObjectTree>().Add(&slot0_);
    DriveIreq(true);
    DriveStatusChange(true);
    DriveCardDetect();
    emu_.Get<PcmciaAutoInsert>().InsertLaunchCompactFlash(slot0_);
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) { reg_space_ = false; });
    emu_.Get<GuestCpuReset>().RegisterResetReleaseListener([this] {
        slot0_.SetPowered(false);
        slot0_.SetResetLine(false);
        DriveIreq(true);
        DriveStatusChange(true);
    });
}

void CasioCompanionPcCard::OnShutdown() { slot0_.OnShutdown(); }

uint32_t CasioCompanionPcCard::MmioBase() const { return kWindowBase; }
uint32_t CasioCompanionPcCard::MmioSize() const { return kWindowSize; }

uint8_t CasioCompanionPcCard::ReadByte(uint32_t addr) {
    const uint32_t off = addr - kWindowBase;
    if (reg_space_) return slot0_.ReadAttribute8(off);
    return slot0_.ReadCommon8(off);
}

void CasioCompanionPcCard::WriteByte(uint32_t addr, uint8_t value) {
    const uint32_t off = addr - kWindowBase;
    if (reg_space_) {
        slot0_.WriteAttribute8(off, value);
        return;
    }
    slot0_.WriteCommon8(off, value);
}

uint16_t CasioCompanionPcCard::ReadHalf(uint32_t addr) {
    if (reg_space_) return Peripheral::ReadHalf(addr);
    return slot0_.ReadCommon16(addr - kWindowBase);
}

void CasioCompanionPcCard::WriteHalf(uint32_t addr, uint16_t value) {
    if (reg_space_) {
        Peripheral::WriteHalf(addr, value);
        return;
    }
    slot0_.WriteCommon16(addr - kWindowBase, value);
}

uint8_t  CasioCompanionPcCard::ReadIo8 (uint32_t off) { return slot0_.ReadIo8(off); }
uint16_t CasioCompanionPcCard::ReadIo16(uint32_t off) { return slot0_.ReadIo16(off); }
void CasioCompanionPcCard::WriteIo8 (uint32_t off, uint8_t  v) { slot0_.WriteIo8(off, v); }
void CasioCompanionPcCard::WriteIo16(uint32_t off, uint16_t v) { slot0_.WriteIo16(off, v); }

void CasioCompanionPcCard::SetRegSpace(bool on) { reg_space_ = on; }

void CasioCompanionPcCard::SetSocketPower(bool on) { slot0_.SetPowered(on); }

void CasioCompanionPcCard::SetResetStrobe(bool on) { slot0_.SetResetLine(on); }

uint16_t CasioCompanionPcCard::StatusReg() const { return status_.Word(slot0_); }

void CasioCompanionPcCard::OnCardDetectChanged(PcmciaSlot&) { DriveCardDetect(); }

void CasioCompanionPcCard::OnReadyIreqLow(PcmciaSlot&) {
    status_.SetReadyIreqLow(true);
    DriveIreq(false);
}

void CasioCompanionPcCard::OnReadyIreqHigh(PcmciaSlot&) {
    status_.SetReadyIreqLow(false);
    DriveIreq(true);
}

void CasioCompanionPcCard::DriveIreq(bool high) {
    emu_.Get<Vr41xxGiu>().SetPinLevel(emu_.Get<CasioCompanionAsicBoard>().CardIreqGiuPin(), high);
}

void CasioCompanionPcCard::OnStatusChange(PcmciaSlot&, bool asserted) { DriveStatusChange(!asserted); }

void CasioCompanionPcCard::DriveStatusChange(bool high) {
    emu_.Get<Vr41xxGiu>().SetPinLevel(emu_.Get<CasioCompanionAsicBoard>().CardStatusChangeGiuPin(), high);
}

void CasioCompanionPcCard::DriveCardDetect() {
    const std::optional<int> pin = emu_.Get<CasioCompanionAsicBoard>().CardDetectGiuPin();
    if (pin) emu_.Get<Vr41xxGiu>().SetPinLevel(*pin, !slot0_.HasCard());
}

void CasioCompanionPcCard::SaveState(StateWriter& w) {
    w.Write("reg_space", reg_space_);
    status_.SaveState(w);
    slot0_.SaveSlotState(w);
}

void CasioCompanionPcCard::RestoreState(StateReader& r) {
    r.Read("reg_space", reg_space_);
    status_.RestoreState(r);
    const bool ready_ireq_low = status_.ReadyIreqLow();
    slot0_.RestoreSlotState(r);
    status_.SetReadyIreqLow(ready_ireq_low);
}

void CasioCompanionPcCard::PostRestore() {
    slot0_.PostRestoreSlot();
    DriveIreq(!status_.ReadyIreqLow());
    DriveStatusChange(!slot0_.StatusChangeLow());
    DriveCardDetect();
}

REGISTER_SERVICE(CasioCompanionPcCard);

}
