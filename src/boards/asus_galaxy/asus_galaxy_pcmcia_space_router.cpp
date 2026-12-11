#include "../../peripherals/pcmcia/pcmcia_space_router.h"

#include "asus_galaxy_family_id.h"
#include "../../peripherals/marvell_cf8381/marvell_cf8381_card.h"
#include "../../peripherals/pcmcia/pcmcia_slot.h"
#include "../../socs/pxa27x/pxa27x_gpio.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>

#include <memory>

namespace cerfcore {

namespace {

constexpr uint32_t kWlanIrqGpio = 78u;

class AsusGalaxyPcmciaSpaceRouter final : public PcmciaSpaceRouter, private PcmciaSlotHost {
public:
    explicit AsusGalaxyPcmciaSpaceRouter(CerfEmulator& emu)
        : PcmciaSpaceRouter(emu), wlan_(emu, *this, {"internal_wlan", "Internal Wi-Fi"}) {}

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    void OnReady() override {
        PcmciaSpaceRouter::OnReady();
        emu_.Get<Pxa27xGpio>().SetInputLevel(kWlanIrqGpio, true);
        ProvideSockets(&wlan_, nullptr);
        wlan_.InsertCard(std::make_unique<MarvellCf8381Card>(emu_));
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
            if (kind == ResetLineKind::Rtc) wlan_.PowerCycleCard();
        });
    }

    void OnShutdown() override { wlan_.OnShutdown(); }

    FastReadFn  FastReader() override { return &Peripheral::SplitWordRead; }
    FastWriteFn FastWriter() override { return &Peripheral::SplitWordWrite; }

private:
    // This soldered card has no user-facing socket.
    void OnCardDetectChanged(PcmciaSlot& slot) override { slot.SetPowered(slot.HasCard()); }
    void OnReadyIreqLow(PcmciaSlot&) override { emu_.Get<Pxa27xGpio>().SetInputLevel(kWlanIrqGpio, false); }
    void OnReadyIreqHigh(PcmciaSlot&) override { emu_.Get<Pxa27xGpio>().SetInputLevel(kWlanIrqGpio, true); }
    void OnStatusChange(PcmciaSlot&, bool) override {}
    uint8_t UndrivenDataLane() const override { return kUnstatedUndrivenDataLane; }

    PcmciaSlot wlan_;
};

}

REGISTER_SERVICE_AS(AsusGalaxyPcmciaSpaceRouter, PcmciaSpaceRouter);

}
