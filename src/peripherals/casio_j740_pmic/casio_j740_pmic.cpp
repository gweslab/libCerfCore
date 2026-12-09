#include <cerfcore/peripherals/peripheral_base.h>

#include "../../core/board_parts.h"
#include "../external_device_clock.h"
#include "../nec_upd89041/nec_upd89041_kj_reset.h"
#include "../peripheral_dispatcher.h"
#include "casio_j740_pmic_part_id.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/log.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>

#include <cstdint>

namespace cerfcore {

namespace {

class CasioJ740Pmic : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override { return emu_.Get<BoardParts>().Has(PartId::CasioJ740Pmic); }

    void OnReady() override {
        clock_    = &emu_.Get<ExternalDeviceClock>();
        watchdog_ = &clock_->AddTimer([this] { WatchdogExpired(); });
        emu_.Get<PeripheralDispatcher>().Register(this);
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
            if (kind == ResetLineKind::Rtc) PowerOn();
        });
    }

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kSize; }

    uint32_t ReadWord(uint32_t addr) override {
        switch (addr - kBase) {
            case kOffCmd0:   return cmd0_;
            case kOffArg0:   return arg0_;
            case kOffStatus: return running_ ? kStatusRunning : kStatusStopped;
            case kOffConfig: return wdt_reset_ ? kConfigWdtReset : 0u;
            default:         HaltUnsupportedAccess("CMCU ReadWord", addr, 0);
        }
    }

    void WriteWord(uint32_t addr, uint32_t value) override {
        switch (addr - kBase) {
            case kOffArg0:
                if (value != 0u && value != kArgStop) HaltUnsupportedAccess("CMCU WriteWord", addr, value);
                arg0_ = value;
                return;
            case kOffCmd0:
                if (value != 0u && !(value == kCmdStop && arg0_ == kArgStop))
                    HaltUnsupportedAccess("CMCU WriteWord", addr, value);
                cmd0_ = value;
                if (value == kCmdStop) Stop();
                return;
            case kOffArg:
                if (value != kArgStart) HaltUnsupportedAccess("CMCU WriteWord", addr, value);
                arg_ = value;
                return;
            case kOffCmd:
                if (value != kCmdStart || arg_ != kArgStart) HaltUnsupportedAccess("CMCU WriteWord", addr, value);
                running_ = true;
                Arm();
                return;
            case kOffTimeout:
                if (value == 0u) HaltUnsupportedAccess("CMCU WriteWord", addr, value);
                timeout_s_ = value;
                if (running_) Arm();
                return;
            case kOffConfig:
                if (value != kConfigWdtReset) HaltUnsupportedAccess("CMCU WriteWord", addr, value);
                wdt_reset_ = false;
                return;
            default: HaltUnsupportedAccess("CMCU WriteWord", addr, value);
        }
    }

    void SaveState(StateWriter& w) override {
        w.Write("cmcu_arg0", arg0_);
        w.Write("cmcu_cmd0", cmd0_);
        w.Write("cmcu_arg", arg_);
        w.Write("cmcu_timeout_s", timeout_s_);
        w.Write<uint8_t>("cmcu_running", running_ ? 1u : 0u);
        w.Write<uint8_t>("cmcu_wdt_reset", wdt_reset_ ? 1u : 0u);
        clock_->SaveTimer(*watchdog_, w, "cmcu_watchdog_");
    }

    void RestoreState(StateReader& r) override {
        uint8_t running = 0u, wdt_reset = 0u;
        r.Read("cmcu_arg0", arg0_);
        r.Read("cmcu_cmd0", cmd0_);
        r.Read("cmcu_arg", arg_);
        r.Read("cmcu_timeout_s", timeout_s_);
        r.Read("cmcu_running", running);
        r.Read("cmcu_wdt_reset", wdt_reset);
        running_   = running != 0u;
        wdt_reset_ = wdt_reset != 0u;
        clock_->RestoreTimer(*watchdog_, r, "cmcu_watchdog_");
    }

    void PostRestore() override { clock_->ResumeTimer(*watchdog_); }

private:
    static constexpr uint32_t kBase           = 0x0A007800u;
    static constexpr uint32_t kSize           = 0x40u;
    static constexpr uint32_t kOffCmd0        = 0x00u;
    static constexpr uint32_t kOffArg0        = 0x04u;
    static constexpr uint32_t kOffCmd         = 0x08u;
    static constexpr uint32_t kOffArg         = 0x0Cu;
    static constexpr uint32_t kOffConfig      = 0x10u;
    static constexpr uint32_t kOffTimeout     = 0x14u;
    static constexpr uint32_t kOffStatus      = 0x34u;
    static constexpr uint32_t kConfigWdtReset = 0x10000u;
    static constexpr uint32_t kArgStop        = 0x35u;
    static constexpr uint32_t kCmdStop        = 0x5Cu;
    static constexpr uint32_t kArgStart       = 0x53u;
    static constexpr uint32_t kCmdStart       = 0x3Au;
    static constexpr uint32_t kStatusStopped  = 0x0u;
    static constexpr uint32_t kStatusRunning  = 0x3u;
    static constexpr int64_t  kNsPerSecond    = 1000000000;

    void Arm() {
        if (timeout_s_ == 0u) {
            clock_->Disarm(*watchdog_);
            return;
        }
        clock_->Arm(*watchdog_, static_cast<int64_t>(timeout_s_) * kNsPerSecond);
    }

    void Stop() {
        running_ = false;
        clock_->Disarm(*watchdog_);
    }

    void WatchdogExpired() {
        LOG(Periph, "[CMCU] watchdog expired after %u s: companion and CPU reset\n", timeout_s_);
        running_   = false;
        wdt_reset_ = true;
        emu_.Get<NecUpd89041KjReset>().Deliver();
    }

    void PowerOn() {
        arg0_      = 0u;
        cmd0_      = 0u;
        arg_       = 0u;
        timeout_s_ = 0u;
        wdt_reset_ = false;
        Stop();
    }

    ExternalDeviceClock*        clock_     = nullptr;
    ExternalDeviceClock::Timer* watchdog_  = nullptr;
    uint32_t                    arg0_      = 0u;
    uint32_t                    cmd0_      = 0u;
    uint32_t                    arg_       = 0u;
    uint32_t                    timeout_s_ = 0u;
    bool                        running_   = false;
    bool                        wdt_reset_ = false;
};

}

REGISTER_SERVICE(CasioJ740Pmic);

}
