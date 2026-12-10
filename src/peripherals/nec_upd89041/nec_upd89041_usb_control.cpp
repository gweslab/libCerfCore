#include "nec_upd89041_usb_control.h"

#include <cerfcore/cpu/emulated_memory.h>
#include "nec_upd89041_usb_board.h"

namespace cerfcore {

REGISTER_SERVICE(NecUpd89041UsbControl);

void NecUpd89041UsbControl::OnReady() {
    NecUpd89041SourceUnit::OnReady();
    auto& board = emu_.Get<NecUpd89041UsbBoard>();
    unit_.Init(emu_.Get<EmulatedMemory>(), [this] { Changed(); });
    unit_.SetPullUp([&board] { return board.PullUp(); });
    board.AddPullUpListener([this] { unit_.Function().PullUpChanged(); });
}

uint8_t NecUpd89041UsbControl::ReadByte(uint32_t addr) {
    const uint32_t off = addr - kCompanionBase;
    if (off != CasioCompanionUsbControl::kOffConfigStat && off != CasioCompanionUsbControl::kOffEp2Count)
        return Peripheral::ReadByte(addr);
    return static_cast<uint8_t>(ReadWord(addr));
}

}
