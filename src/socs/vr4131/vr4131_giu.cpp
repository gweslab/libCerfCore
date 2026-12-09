#include "../vr41xx/vr4122_layout_giu.h"
#include "../vr41xx/vr41xx_wide_access.h"

#include "vr4131_id.h"
#include <cerfcore/core/log.h>

namespace cerfcore {

namespace {

constexpr int      kIoSelPins      = 16;
constexpr uint32_t kOddHalfLowLane = 0x1u;
constexpr uint32_t kOddHalfHiLane  = 0x2u;

class Vr4131Giu : public Vr41xxDwordAsHalves<Vr4122LayoutGiu<SocId::Vr4131>> {
public:
    using Vr41xxDwordAsHalves::Vr41xxDwordAsHalves;

    PinDrive OutputDrive(int gpio) override {
        if (gpio < 0 || gpio >= kIoSelPins)
            emu_.Get<Fatal>().Die("Vr4131Giu::OutputDrive: GPIO%d is not modeled", gpio);
        return IoSelOutputDrive(gpio);
    }

    void WriteByte(uint32_t addr, uint8_t value) override {
        const uint32_t off = addr - MmioBase();
        if (off != kOddHalfLowLane && off != kOddHalfHiLane) HaltUnsupportedAccess("WriteByte", addr, value);
        LOG(Periph, "[GIU] byte write 0x%08X = 0x%02X has no effect\n", addr, value);
    }
};

}

REGISTER_SERVICE_AS(Vr4131Giu, Vr41xxGiu);

}
