#pragma once

#include <cerfcore/peripherals/peripheral_base.h>

#include "../casio_companion_audio/casio_companion_codec_port.h"
#include "../casio_companion_touch/casio_companion_touch.h"

#include <cstdint>

namespace cerfcore {

class NecUpd89041Interrupts;

class NecUpd89041AnalogUnit : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override;
    void OnReady() override;

    uint32_t MmioBase() const override;
    uint32_t MmioSize() const override;

    uint32_t ReadWord(uint32_t addr) override;
    void     WriteWord(uint32_t addr, uint32_t value) override;
    uint16_t ReadHalf(uint32_t addr) override;
    void     WriteHalf(uint32_t addr, uint16_t value) override;

    void SetPen(bool down, int surface_x, int surface_y) { touch_.SetPen(down, surface_x, surface_y); }
    void CaptureLost() { touch_.OnCaptureLost(); }
    void PressPanelZone(uint16_t panel_x, uint16_t panel_y) { touch_.PressPanelZone(panel_x, panel_y); }
    void ReleasePanelZone() { touch_.ReleasePanelZone(); }

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override;

private:
    void DriveSource();

    NecUpd89041Interrupts*  interrupts_ = nullptr;
    CasioCompanionTouch     touch_;
    CasioCompanionCodecPort codec_;
};

}
