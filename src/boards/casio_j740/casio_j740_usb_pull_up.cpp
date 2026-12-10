#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "../../peripherals/nec_upd89041/nec_upd89041_usb_board.h"
#include "../../peripherals/pin_drive.h"
#include "../../socs/vr41xx/vr41xx_giu.h"
#include "casio_j740_family_id.h"

namespace cerfcore {

namespace {

constexpr int kPullUpGpio = 4;

class CasioJ740UsbPullUp : public NecUpd89041UsbBoard {
public:
    using NecUpd89041UsbBoard::NecUpd89041UsbBoard;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    bool PullUp() const override { return emu_.Get<Vr41xxGiu>().OutputDrive(kPullUpGpio) == PinDrive::kLow; }

    void AddPullUpListener(std::function<void()> fn) override {
        emu_.Get<Vr41xxGiu>().RegisterOutputDriveListener(std::move(fn));
    }
};

}

REGISTER_SERVICE_AS(CasioJ740UsbPullUp, NecUpd89041UsbBoard);

}
