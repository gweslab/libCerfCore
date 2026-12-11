#include "asus_galaxy_family_id.h"
#include "asus_galaxy_io_expander.h"
#include "../../peripherals/mmc/sd_memory_card_socket.h"
#include "../../socs/pxa27x/pxa27x_gpio.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {
namespace {

constexpr uint32_t kPowerGpio = 88u;

class AsusGalaxyMiniSd final : public SdMemoryCardSocket {
public:
    using SdMemoryCardSocket::SdMemoryCardSocket;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    void OnReady() override {
        SdMemoryCardSocket::OnReady();
        emu_.Get<Pxa27xGpio>().RegisterOutputObserver([this](const Pxa2xxGpio::OutputPins& pins, bool) {
            SetPowered(pins.Driven(kPowerGpio) && !pins.High(kPowerGpio));
        });
    }

    std::string ObjectId() const override { return "minisd"; }
    std::string ObjectName() const override { return "MiniSD"; }

protected:
    uint32_t SlotIndex() const override { return 0u; }
    void MediaPresenceChanged(bool present) override { emu_.Get<AsusGalaxyIoExpander>().SetCardPresent(present); }
};

}

REGISTER_SERVICE(AsusGalaxyMiniSd);

}
