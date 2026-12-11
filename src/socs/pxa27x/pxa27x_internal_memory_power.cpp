#include "pxa270_id.h"
#include "../../peripherals/peripheral_dispatcher.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/peripherals/peripheral_base.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {
namespace {

// PXA27x internal memory controller, also described by IMPMCR and IMPMSR
// in Linux's PXA register definitions. Standby retains the SRAM contents.
class Pxa27xInternalMemoryPower final : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetSocId() == SocId::Pxa270;
    }

    void OnReady() override {
        emu_.Get<PeripheralDispatcher>().Register(this);
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
            if (kind != ResetLineKind::Other) control_ = 0;
        });
    }

    uint32_t MmioBase() const override { return 0x58000000u; }
    uint32_t MmioSize() const override { return 0x1000u; }

    uint32_t ReadWord(uint32_t addr) override {
        switch (addr - MmioBase()) {
        case kControl: return control_;
        case kStatus: return StandbyStatus();
        default: HaltUnsupportedAccess("ReadWord", addr, 0);
        }
    }

    void WriteWord(uint32_t addr, uint32_t value) override {
        if (addr - MmioBase() != kControl) HaltUnsupportedAccess("WriteWord", addr, value);
        control_ = value & kControlMask;
    }

    void SaveState(StateWriter& w) override { w.Write("control", control_); }
    void RestoreState(StateReader& r) override { r.Read("control", control_); }

private:
    uint32_t StandbyStatus() const {
        uint32_t status = 0;
        for (uint32_t bank = 0; bank < 4; ++bank) {
            const uint32_t mode = (control_ >> (16 + 2 * bank)) & 3u;
            if (mode == 1u) status |= 1u << (2 * bank);
        }
        return status;
    }

    static constexpr uint32_t kControl = 0;
    static constexpr uint32_t kStatus = 8;
    static constexpr uint32_t kControlMask = 0x00FF0FFFu;
    uint32_t control_ = 0;
};

}

REGISTER_SERVICE(Pxa27xInternalMemoryPower);

}
