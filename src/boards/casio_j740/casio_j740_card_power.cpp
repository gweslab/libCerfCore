#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/service.h>

#include "../../peripherals/nec_upd89041/nec_upd89041_card_socket.h"
#include "../../socs/vr41xx/vr41xx_giu.h"
#include "casio_j740_family_id.h"

namespace cerfcore {

namespace {

constexpr int kCardVccGpio = 5;

class CasioJ740CardPower : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    void OnReady() override {
        giu_    = &emu_.Get<Vr41xxGiu>();
        socket_ = &emu_.Get<NecUpd89041CardSocket>();
        giu_->RegisterOutputDriveListener([this] { Update(); });
        Update();
    }

private:
    void Update() { socket_->SetCardPower(giu_->OutputDrive(kCardVccGpio) == PinDrive::kHigh); }

    Vr41xxGiu*             giu_    = nullptr;
    NecUpd89041CardSocket* socket_ = nullptr;
};

}

REGISTER_SERVICE(CasioJ740CardPower);

}
