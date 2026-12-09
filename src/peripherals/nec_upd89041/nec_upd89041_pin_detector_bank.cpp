#include "nec_upd89041_pin_detector_bank.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kOffSummary  = NecUpd89041PinDetectorBank::kBlockOffset;
constexpr uint32_t kOffFirstPin = kOffSummary + 4u;
constexpr uint32_t kDockPinBit  = 4u;

struct PinSlot {
    uint32_t bit;
    bool     level_high;
};

constexpr std::array<PinSlot, NecUpd89041PinDetectorBank::kPinCount> kPinSlots = {
    {{0u, true}, {1u, false}, {2u, true}, {3u, false}, {7u, false}}};
constexpr size_t   kNoSlot       = kPinSlots.size();
constexpr uint32_t kClearOnlyBit = 7u;

}

void NecUpd89041PinDetectorBank::PowerOn() {
    for (CasioCompanionPinWord& pin : pins_) pin.PowerOn();
    dock_.PowerOn();
}

NecUpd89041PinDetectorBank::Access NecUpd89041PinDetectorBank::ReadHalf(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (companion_off != kOffSummary) return Access::kRejected;
    out = Summary();
    return Access::kHandled;
}

NecUpd89041PinDetectorBank::Access NecUpd89041PinDetectorBank::WriteHalf(uint32_t companion_off, uint16_t) const {
    return Owns(companion_off) ? Access::kRejected : Access::kNotMine;
}

NecUpd89041PinDetectorBank::Access NecUpd89041PinDetectorBank::ReadWord(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (companion_off == kOffSummary) {
        out = Summary();
        return Access::kHandled;
    }
    if (dock_.Owns(companion_off)) return dock_.Read(companion_off, out);
    const size_t slot = Slot(companion_off);
    if (slot == kNoSlot || kPinSlots[slot].bit == kClearOnlyBit) return Access::kRejected;
    out = pins_[slot].Read();
    return Access::kHandled;
}

NecUpd89041PinDetectorBank::Access NecUpd89041PinDetectorBank::WriteWord(uint32_t companion_off, uint32_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (dock_.Owns(companion_off)) return dock_.Write(companion_off, value);
    const size_t slot = Slot(companion_off);
    if (slot == kNoSlot || (kPinSlots[slot].bit == kClearOnlyBit && value != 0u) || !pins_[slot].Write(value))
        return Access::kRejected;
    return Access::kHandled;
}

void NecUpd89041PinDetectorBank::SaveState(StateWriter& w) const {
    for (const CasioCompanionPinWord& pin : pins_) pin.SaveState(w, "pin_detector_word");
    dock_.SaveState(w);
}

void NecUpd89041PinDetectorBank::RestoreState(StateReader& r) {
    for (CasioCompanionPinWord& pin : pins_) pin.RestoreState(r, "pin_detector_word");
    dock_.RestoreState(r);
}

void NecUpd89041PinDetectorBank::SetPinLevel(uint32_t pin, bool high) {
    if (pin == kDockPinBit) {
        dock_.SetLevel(high);
        return;
    }
    pins_[SlotOfPin(pin)].SetLevel(high);
}

size_t NecUpd89041PinDetectorBank::Slot(uint32_t companion_off) {
    if (companion_off < kOffFirstPin || (companion_off & 3u) != 0u) return kNoSlot;
    return SlotOfPin((companion_off - kOffFirstPin) / 4u);
}

size_t NecUpd89041PinDetectorBank::SlotOfPin(uint32_t pin) {
    for (size_t slot = 0; slot < kPinSlots.size(); ++slot) {
        if (kPinSlots[slot].bit == pin) return slot;
    }
    return kNoSlot;
}

std::array<CasioCompanionPinWord, NecUpd89041PinDetectorBank::kPinCount> NecUpd89041PinDetectorBank::MakePins() {
    return {CasioCompanionPinWord{kPinSlots[0].level_high}, CasioCompanionPinWord{kPinSlots[1].level_high},
            CasioCompanionPinWord{kPinSlots[2].level_high}, CasioCompanionPinWord{kPinSlots[3].level_high},
            CasioCompanionPinWord{kPinSlots[4].level_high}};
}

uint32_t NecUpd89041PinDetectorBank::Summary() const {
    uint32_t summary = dock_.Interrupt() ? 1u << kDockPinBit : 0u;
    for (size_t slot = 0; slot < pins_.size(); ++slot) {
        if (pins_[slot].Interrupt()) summary |= 1u << kPinSlots[slot].bit;
    }
    return summary;
}

}
