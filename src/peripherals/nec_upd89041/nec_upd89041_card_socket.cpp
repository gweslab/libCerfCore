#include "nec_upd89041_card_socket.h"

#include "nec_upd89041_interrupts.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/machine_object_tree.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>
#include "../pcmcia/pcmcia_auto_insert.h"
#include "../pcmcia/pcmcia_host_cycles.h"

namespace cerfcore {

namespace {

using namespace cerf_nec_upd89041_detail;

constexpr char kCfSlotId[]    = "cf_slot";
constexpr char kCfSlotLabel[] = "CompactFlash slot";

constexpr uint32_t kRegReset  = 0x04u / 2u;
constexpr uint32_t kRegStatus = kOffCardStatus / 2u;
constexpr uint32_t kRegWidths = kOffCardWidths / 2u;
constexpr uint32_t kRegCause  = kOffCardCause / 2u;
constexpr uint32_t kRegPin0   = kOffCardPinFirst / 2u;

constexpr uint32_t kPinIreq         = 0u;
constexpr uint32_t kPinStatusChange = 1u;
constexpr uint32_t kPinCardDetect   = 5u;

constexpr uint16_t kResetAsserted = 0x0001u;
constexpr uint16_t kStatusNoCard  = 0x0006u;
constexpr uint16_t kStatusReady   = 0x0001u;

constexpr uint16_t kWidthIo        = 0x0001u;
constexpr uint16_t kWidthCommon    = 0x0002u;
constexpr uint16_t kWidthAttribute = 0x0004u;

constexpr uint32_t kIoBase        = 0x0A00C000u;
constexpr uint32_t kAttributeBase = 0x0A00D000u;
constexpr uint32_t kCommonBase    = 0x0A00E000u;
constexpr uint32_t kWindowEnd     = 0x0A00F000u;

}

NecUpd89041CardSocket::NecUpd89041CardSocket(CerfEmulator& emu)
    : NecUpd89041Window(emu),
      slot_(emu, *this, {kCfSlotId, kCfSlotLabel}),
      pins_{{CasioCompanionPinWord{true}, CasioCompanionPinWord{true}, CasioCompanionPinWord{false},
             CasioCompanionPinWord{false}, CasioCompanionPinWord{false}, CasioCompanionPinWord{true},
             CasioCompanionPinWord{false}}} {}

void NecUpd89041CardSocket::OnReady() {
    NecUpd89041Window::OnReady();
    for (CasioCompanionPinWord& pin : pins_) pin.PowerOn();
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
        if (kind != ResetLineKind::Rtc) return;
        for (CasioCompanionPinWord& pin : pins_) pin.PowerOn();
        Drive();
    });
    emu_.Get<MachineObjectTree>().Add(&slot_);
    emu_.Get<PcmciaAutoInsert>().InsertLaunchCompactFlash(slot_);
    RestoreLevels();
    Drive();
}

void NecUpd89041CardSocket::OnShutdown() { slot_.OnShutdown(); }

void NecUpd89041CardSocket::SetCardPower(bool on) { slot_.SetPowered(on); }

void NecUpd89041CardSocket::UpdateLevels() {
    pins_[kPinIreq].SetLevel(!ireq_low_.load(std::memory_order_acquire));
    pins_[kPinStatusChange].SetLevel(!slot_.StatusChangeLow());
    pins_[kPinCardDetect].SetLevel(!slot_.HasCard());
    Drive();
}

void NecUpd89041CardSocket::RestoreLevels() {
    pins_[kPinIreq].RestoreLevel(!ireq_low_.load(std::memory_order_acquire));
    pins_[kPinStatusChange].RestoreLevel(!slot_.StatusChangeLow());
    pins_[kPinCardDetect].RestoreLevel(!slot_.HasCard());
}

uint16_t NecUpd89041CardSocket::Status() const {
    if (!slot_.HasCard()) return kStatusNoCard;
    return slot_.IsPowered() && !ireq_low_.load(std::memory_order_acquire) ? kStatusReady : 0u;
}

uint16_t NecUpd89041CardSocket::Cause() const {
    uint16_t cause = 0u;
    for (uint32_t pin = 0; pin < kCardPins; ++pin) {
        if (pins_[pin].Interrupt()) cause = static_cast<uint16_t>(cause | (1u << pin));
    }
    return cause;
}

void NecUpd89041CardSocket::Drive() {
    emu_.Get<NecUpd89041Interrupts>().PublishSource(CasioCompanionInterrupts::kSourceCardSocket,
                                                    [this] { return Cause() != 0u; });
}

uint16_t NecUpd89041CardSocket::SampleRegister(uint32_t i, uint32_t addr) {
    if (i == kRegStatus) return Status();
    if (i == kRegCause) return Cause();
    const uint32_t pin = (i - kRegPin0) / 2u;
    if (i >= kRegPin0 && pin < kCardPins && (i - kRegPin0) % 2u == 0u)
        return static_cast<uint16_t>(pins_[pin].Read());
    HaltUnsupportedAccess("card socket read", addr, 0);
}

void NecUpd89041CardSocket::WriteHooked(uint32_t i, uint32_t addr, uint16_t value) {
    const uint32_t pin = (i - kRegPin0) / 2u;
    if (i < kRegPin0 || pin >= kCardPins || (i - kRegPin0) % 2u != 0u || !pins_[pin].Write(value))
        HaltUnsupportedAccess("card socket pin write", addr, value);
    Drive();
}

void NecUpd89041CardSocket::AfterStore(uint32_t i) {
    if (i == kRegReset) DriveResetLine();
}

void NecUpd89041CardSocket::AfterReset() { DriveResetLine(); }

void NecUpd89041CardSocket::DriveResetLine() {
    slot_.SetResetLine((StoredReg(kRegReset) & kResetAsserted) != 0u);
}

NecUpd89041CardSocket::Space NecUpd89041CardSocket::Decode(uint32_t addr, uint32_t& offset) {
    if (addr >= kIoBase && addr < kAttributeBase) {
        offset = addr - kIoBase;
        return Space::kIo;
    }
    if (addr >= kAttributeBase && addr < kCommonBase) {
        offset = addr - kAttributeBase;
        return Space::kAttribute;
    }
    if (addr >= kCommonBase && addr < kWindowEnd) {
        offset = addr - kCommonBase;
        return Space::kCommon;
    }
    HaltUnsupportedAccess("card window decode", addr, 0);
}

bool NecUpd89041CardSocket::SixteenBitPath(Space space) const {
    uint16_t eight_bit_window = 0u;
    switch (space) {
        case Space::kAttribute: eight_bit_window = kWidthAttribute; break;
        case Space::kCommon:    eight_bit_window = kWidthCommon; break;
        case Space::kIo:        eight_bit_window = kWidthIo; break;
    }
    return (StoredReg(kRegWidths) & eight_bit_window) == 0u;
}

uint32_t NecUpd89041CardSocket::ReadWindow(uint32_t addr, unsigned bytes) {
    uint32_t offset = 0u;
    const Space space = Decode(addr, offset);
    const bool sixteen = SixteenBitPath(space);
    if (space == Space::kIo)
        return ReadCardIo(slot_, offset, sixteen ? PcmciaIoWidth::kSixteenBit : PcmciaIoWidth::kEightBit, bytes);
    return ReadCardMemory(slot_, offset, space == Space::kAttribute, sixteen, bytes);
}

void NecUpd89041CardSocket::WriteWindow(uint32_t addr, unsigned bytes, uint32_t value) {
    uint32_t offset = 0u;
    const Space space = Decode(addr, offset);
    const bool sixteen = SixteenBitPath(space);
    if (space == Space::kIo) {
        WriteCardIo(slot_, offset, sixteen ? PcmciaIoWidth::kSixteenBit : PcmciaIoWidth::kEightBit, bytes, value);
        return;
    }
    WriteCardMemory(slot_, offset, space == Space::kAttribute, sixteen, bytes, value);
}

uint8_t NecUpd89041CardSocket::ReadWindow8(uint32_t addr) {
    return static_cast<uint8_t>(ReadWindow(addr, 1u));
}

uint16_t NecUpd89041CardSocket::ReadWindow16(uint32_t addr) {
    return static_cast<uint16_t>(ReadWindow(addr, 2u));
}

void NecUpd89041CardSocket::WriteWindow8(uint32_t addr, uint8_t value) { WriteWindow(addr, 1u, value); }

void NecUpd89041CardSocket::WriteWindow16(uint32_t addr, uint16_t value) { WriteWindow(addr, 2u, value); }

void NecUpd89041CardSocket::OnCardDetectChanged(PcmciaSlot&) { UpdateLevels(); }

void NecUpd89041CardSocket::OnReadyIreqLow(PcmciaSlot&) {
    ireq_low_.store(true, std::memory_order_release);
    UpdateLevels();
}

void NecUpd89041CardSocket::OnReadyIreqHigh(PcmciaSlot&) {
    ireq_low_.store(false, std::memory_order_release);
    UpdateLevels();
}

void NecUpd89041CardSocket::OnStatusChange(PcmciaSlot&, bool) { UpdateLevels(); }

void NecUpd89041CardSocket::SaveState(StateWriter& w) {
    NecUpd89041Window::SaveState(w);
    slot_.SaveSlotState(w);
    for (const CasioCompanionPinWord& pin : pins_) pin.SaveState(w, "card_pin_word");
    w.Write<uint8_t>("card_ireq_low", ireq_low_.load(std::memory_order_acquire) ? 1u : 0u);
}

void NecUpd89041CardSocket::RestoreState(StateReader& r) {
    NecUpd89041Window::RestoreState(r);
    slot_.RestoreSlotState(r);
    for (CasioCompanionPinWord& pin : pins_) pin.RestoreState(r, "card_pin_word");
    uint8_t ireq_low = 0u;
    r.Read("card_ireq_low", ireq_low);
    ireq_low_.store(ireq_low != 0u, std::memory_order_release);
    RestoreLevels();
}

void NecUpd89041CardSocket::PostRestore() {
    slot_.PostRestoreSlot();
    Drive();
}

REGISTER_SERVICE(NecUpd89041CardSocket);

}
