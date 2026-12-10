#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/peripherals/peripheral_base.h>
#include "../../peripherals/peripheral_dispatcher.h"
#include "../vr4122/vr4122_id.h"
#include "../vr4131/vr4131_id.h"
#include "vr4122_layout_scu.h"

#include <cstdint>
#include <string_view>

namespace cerfcore {

namespace {

constexpr uint32_t kBase            = 0x0F001000u;
constexpr uint32_t kSize            = 0x00000020u;
constexpr uint32_t kOffErrorLow     = 0x04u;
constexpr uint32_t kOffErrorHigh    = 0x06u;
constexpr uint32_t kOffInterruptReq = 0x08u;

class Vr4122LayoutScuWindow : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override {
        const std::string_view soc = emu_.Get<BoardContext>().GetSocId();
        return soc == SocId::Vr4122 || soc == SocId::Vr4131;
    }

    void OnReady() override { emu_.Get<PeripheralDispatcher>().Register(this); }

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kSize; }

    uint16_t ReadHalf(uint32_t addr) override {
        switch (addr - kBase) {
            case kOffErrorLow:     return emu_.Get<Vr4122LayoutScu>().ErrorAddressLow();
            case kOffErrorHigh:    return emu_.Get<Vr4122LayoutScu>().ErrorAddressHigh();
            case kOffInterruptReq: return emu_.Get<Vr4122LayoutScu>().InterruptRequest();
            default: HaltUnsupportedAccess("VR4122-layout SCU ReadHalf", addr, 0);
        }
    }

    void SaveState(StateWriter& w) override { emu_.Get<Vr4122LayoutScu>().SaveState(w); }
    void RestoreState(StateReader& r) override { emu_.Get<Vr4122LayoutScu>().RestoreState(r); }
    void PostRestore() override { emu_.Get<Vr4122LayoutScu>().PostRestore(); }
};

}

REGISTER_SERVICE(Vr4122LayoutScuWindow);

}
