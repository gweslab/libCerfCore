#pragma once

#include "../casio_companion_pins/casio_companion_pin_word.h"
#include "../pcmcia/pcmcia_slot.h"
#include "nec_upd89041_window.h"

#include <array>
#include <atomic>
#include <cstdint>

namespace cerfcore {

namespace cerf_nec_upd89041_detail {

constexpr uint32_t kCardSocketBase  = 0x0A00A000u;
constexpr uint32_t kOffCardStatus   = 0x08u;
constexpr uint32_t kOffCardWidths   = 0x1Cu;
constexpr uint32_t kOffCardPinFirst = 0x20u;
constexpr uint32_t kCardPins        = 7u;
constexpr uint32_t kOffCardCause    = 0x3Cu;
constexpr uint16_t kCardWindowBits  = 0x0007u;

constexpr RegSpec SampledPin() {
    return RegSpec{ReadKind::kSampled, WriteKind::kHooked, 0xFFFFu, 0x0000u, 0x0000u, OtherReset::kRetain};
}

constexpr RegWindowModel CardSocketModel() {
    RegWindowModel m = WordWindow(kCardSocketBase, 0x40u);
    SetWord(m, 0x00u, ReadKind::kStored, WriteKind::kStored);
    SetWord(m, 0x04u, ReadKind::kStored, WriteKind::kStored);
    m.reg[kOffCardStatus / 2u] = RegSpec{ReadKind::kSampled, WriteKind::kDrop, 0x0000u, 0x0000u, 0xFFFEu,
                                         OtherReset::kRetain};
    m.reg[kOffCardStatus / 2u + 1u] = kWordHigh;
    SetAcceptedWord(m, 0x0Cu, ReadKind::kFatal, 0x0000u);
    SetWord(m, 0x10u, ReadKind::kFatal, WriteKind::kStored);
    SetWord(m, 0x14u, ReadKind::kFatal, WriteKind::kStored);
    SetWord(m, 0x18u, ReadKind::kFatal, WriteKind::kStored);
    SetGuardedWord(m, kOffCardWidths, {.settable = kCardWindowBits});
    for (uint32_t pin = 0; pin < kCardPins; ++pin) {
        m.reg[(kOffCardPinFirst + 4u * pin) / 2u]      = SampledPin();
        m.reg[(kOffCardPinFirst + 4u * pin) / 2u + 1u] = kWordHigh;
    }
    SetWord(m, kOffCardCause, ReadKind::kSampled, WriteKind::kFatal);
    return m;
}

inline constexpr RegWindowModel kCardSocketModel = CardSocketModel();

}

class NecUpd89041CardSocket : public cerf_nec_upd89041_detail::NecUpd89041Window<cerf_nec_upd89041_detail::kCardSocketModel>,
                              public PcmciaSlotHost {
public:
    explicit NecUpd89041CardSocket(CerfEmulator& emu);

    void OnReady() override;
    void OnShutdown() override;

    void SetCardPower(bool on);

    uint8_t  ReadWindow8  (uint32_t addr);
    uint16_t ReadWindow16 (uint32_t addr);
    void     WriteWindow8 (uint32_t addr, uint8_t value);
    void     WriteWindow16(uint32_t addr, uint16_t value);

    void OnCardDetectChanged(PcmciaSlot& slot) override;
    void OnReadyIreqLow     (PcmciaSlot& slot) override;
    void OnReadyIreqHigh    (PcmciaSlot& slot) override;
    void OnStatusChange     (PcmciaSlot& slot, bool low) override;
    uint8_t UndrivenDataLane() const override { return kUndrivenDataLane; }

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override;

protected:
    uint16_t SampleRegister(uint32_t i, uint32_t addr) override;
    void     WriteHooked(uint32_t i, uint32_t addr, uint16_t value) override;
    void     AfterStore(uint32_t i) override;
    void     AfterReset() override;

private:
    enum class Space { kIo, kAttribute, kCommon };

    static constexpr uint8_t kUndrivenDataLane = 0x00u;

    Space    Decode(uint32_t addr, uint32_t& offset);
    bool     SixteenBitPath(Space space) const;
    uint32_t ReadWindow (uint32_t addr, unsigned bytes);
    void     WriteWindow(uint32_t addr, unsigned bytes, uint32_t value);
    void     UpdateLevels();
    void     RestoreLevels();
    uint16_t Status() const;
    uint16_t Cause() const;
    void     Drive();
    void     DriveResetLine();

    PcmciaSlot                                          slot_;
    std::array<CasioCompanionPinWord, cerf_nec_upd89041_detail::kCardPins> pins_;
    std::atomic<bool>                                   ireq_low_{false};
};

}
