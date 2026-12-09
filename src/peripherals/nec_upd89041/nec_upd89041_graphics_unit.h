#pragma once

#include "nec_upd89041_lcd.h"
#include "nec_upd89041_unit.h"

namespace cerfcore {

namespace cerf_nec_upd89041_detail {

template <class Engine>
class NecUpd89041GraphicsUnit : public NecUpd89041Unit<Engine> {
public:
    using NecUpd89041Unit<Engine>::NecUpd89041Unit;

    void OnReady() override {
        this->unit_.Init(this->emu_, this->emu_.template Get<NecUpd89041Lcd>().Vram(), NecUpd89041Lcd::kFrameBytes);
        NecUpd89041Unit<Engine>::OnReady();
    }
};

}

}
