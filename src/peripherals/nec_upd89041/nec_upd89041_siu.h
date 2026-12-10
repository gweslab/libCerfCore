#pragma once

#include "../casio_companion_siu/casio_companion_siu.h"

#include <cstdint>

namespace cerfcore {

class NecUpd89041CommMode;
class NecUpd89041PinDetectors;
class NecUpd89041SerialDockBoard;

class NecUpd89041Siu : public CasioCompanionSiu {
public:
    using CasioCompanionSiu::CasioCompanionSiu;

    bool ShouldRegister() override;
    void OnReady() override;

    void SetModemInputs(bool cts, bool dsr, bool ri, bool dcd) override;

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;

protected:
    void OnLineReset(ResetLineKind kind) override;
    void SetInterruptLine(bool pending) override;

private:
    NecUpd89041CommMode*        comm_        = nullptr;
    NecUpd89041PinDetectors*    pins_        = nullptr;
    NecUpd89041SerialDockBoard* dock_board_  = nullptr;
    uint32_t                    carrier_pin_ = 0u;
};

}
