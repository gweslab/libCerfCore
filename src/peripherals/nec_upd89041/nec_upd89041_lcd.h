#pragma once

#include "../../lcd/display_size_latch.h"
#include "nec_upd89041_lcd_board.h"
#include "nec_upd89041_window.h"

#include <cstdint>

namespace cerfcore {

namespace cerf_nec_upd89041_detail {

inline constexpr uint32_t kLcdBase            = 0x0A000C00u;
inline constexpr uint32_t kLcdOffPower        = 0x48u;
inline constexpr uint32_t kLcdOffPanelSerial  = 0x4Cu;
inline constexpr uint16_t kLcdPowerBits       = 0x030Fu;
inline constexpr uint16_t kLcdPanelSerialBits = 0x0007u;

struct LcdFixedWord {
    uint32_t off;
    uint16_t value;
};

inline constexpr LcdFixedWord kLcdFixedWords[] = {
    {0x00u, 0x0020u}, {0x04u, 0x0002u}, {0x08u, 0x0050u}, {0x0Cu, 0x00F1u}, {0x10u, 0x0002u},
    {0x14u, 0x0000u}, {0x1Cu, 0x0000u}, {0x24u, 0x0014u}, {0x2Cu, 0x0001u}, {0x30u, 0x0001u},
};

constexpr RegWindowModel LcdModel() {
    RegWindowModel m = WordWindow(kLcdBase, 0x80u);
    for (const LcdFixedWord& w : kLcdFixedWords) {
        m.reg[w.off / 2u]      = RegSpec{ReadKind::kFatal, WriteKind::kHooked, 0xFFFFu, 0u, 0u, OtherReset::kRetain};
        m.reg[w.off / 2u + 1u] = kWordHigh;
    }
    SetWord(m, kLcdOffPower, ReadKind::kStored, WriteKind::kStored);
    m.reg[kLcdOffPower / 2u].wmask        = kLcdPowerBits;
    m.reg[kLcdOffPower / 2u].fatal_on_set = static_cast<uint16_t>(~kLcdPowerBits);
    SetWord(m, kLcdOffPanelSerial, ReadKind::kStored, WriteKind::kStored);
    m.reg[kLcdOffPanelSerial / 2u].wmask        = kLcdPanelSerialBits;
    m.reg[kLcdOffPanelSerial / 2u].fatal_on_set = static_cast<uint16_t>(~kLcdPanelSerialBits);
    return m;
}

inline constexpr RegWindowModel kLcdModel = LcdModel();

}

class NecUpd89041Lcd : public cerf_nec_upd89041_detail::NecUpd89041Window<cerf_nec_upd89041_detail::kLcdModel> {
public:
    static constexpr uint32_t kFrameStrideBytes = 512u;
    static constexpr uint32_t kFrameBytes       = 0x40000u;

    using NecUpd89041Window::NecUpd89041Window;

    void OnReady() override;

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;

    bool           PanelOn() const;
    const uint8_t* Frame() const { return frame_; }
    uint8_t*       Vram() { return frame_; }

protected:
    void BeforeStore(uint32_t i, uint16_t value) override;
    void AfterStore(uint32_t i) override;
    void WriteHooked(uint32_t i, uint32_t addr, uint16_t value) override;

private:
    uint8_t*             frame_ = nullptr;
    NecUpd89041LcdBoard* board_ = nullptr;
    DisplaySizeLatch     size_latch_;
};

}
