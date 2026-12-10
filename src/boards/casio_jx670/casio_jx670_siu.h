#pragma once

#include "../../peripherals/casio_companion_siu/casio_companion_siu.h"

namespace cerfcore {

class CasioJx670Siu : public CasioCompanionSiu {
public:
    using CasioCompanionSiu::CasioCompanionSiu;

    bool ShouldRegister() override;
    void OnReady() override { AttachUart(); }

    bool Owns(uint32_t addr) const { return addr - MmioBase() < MmioSize(); }

protected:
    void SetInterruptLine(bool pending) override;
};

}
