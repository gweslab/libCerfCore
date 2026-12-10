#include "asus_galaxy_family_id.h"
#include "../../peripherals/asus_gem02a/gem02a_modem.h"
#include "../../socs/pxa27x/pxa27x_ffuart.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>

namespace cerfcore {
namespace {

class AsusGalaxyModem : public Service, private UartLineDevice {
public:
    using Service::Service;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    void OnReady() override {
        uart_ = &emu_.Get<Pxa27xFfuart>();
        modem_.BindUart(*uart_);
        uart_->SetEndpoint(&modem_);
        uart_->SetBoardPeripheralState(this);
        modem_.ResendModemInputs();

        auto& reset = emu_.Get<GuestCpuReset>();
        reset.RegisterResetListener([this, &reset](ResetLineKind kind) {
            if (reset.PowerOnReset(kind)) modem_.Reset();
            else modem_.ResendModemInputs();
        });
    }

    void OnShutdown() override {
        if (!uart_) return;
        uart_->SetBoardPeripheralState(nullptr);
        uart_->SetEndpoint(nullptr);
    }

private:
    void SaveState(StateWriter& w) override { modem_.Save(w); }
    void RestoreState(StateReader& r) override { modem_.Restore(r); }

    Gem02aModem modem_;
    Pxa27xFfuart* uart_ = nullptr;
};

}

REGISTER_SERVICE(AsusGalaxyModem);

}
