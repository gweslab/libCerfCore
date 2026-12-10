#pragma once

#include "vr41xx_giu_impl.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>

#include <cstdint>
#include <string_view>

namespace cerfcore {

inline constexpr cerf_vr41xx_giu_detail::Vr41xxGiuModel kVr4122LayoutGiuModel = {
    0x0F000140u,
    0x20u,
    0u,
    true,
    true,
    false,
    false,
    0u,
    0u,
};

template <const std::string_view& Soc>
class Vr4122LayoutGiu : public cerf_vr41xx_giu_detail::Vr41xxGiuCore<Soc, kVr4122LayoutGiuModel, Vr41xxGiu> {
    using Core = cerf_vr41xx_giu_detail::Vr41xxGiuCore<Soc, kVr4122LayoutGiuModel, Vr41xxGiu>;

public:
    using Core::Core;

    void OnReady() override {
        Core::OnReady();
        this->emu_.template Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
            if (kind == ResetLineKind::Rtc) {
                podaten_ = 0;
                podatl_  = 0;
            }
        });
    }

    uint16_t ReadHalf(uint32_t addr) override {
        switch (addr - this->MmioBase()) {
            case kTailPodatEn: return podaten_;
            case kTailPodatL:  return podatl_;
            default: return Core::ReadHalf(addr);
        }
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        switch (addr - this->MmioBase()) {
            case kTailPodatEn:
                podaten_ = static_cast<uint16_t>(value & kPioenMask);
                return;
            case kTailPodatL:
                podatl_ = static_cast<uint16_t>(value & kPioenMask);
                return;
            default: Core::WriteHalf(addr, value); return;
        }
    }

    PinDrive OutputDrive(int gpio) override {
        Peripheral::emu_.template Get<Fatal>().Die("Vr4122LayoutGiu::OutputDrive: GPIO%d is not modeled", gpio);
    }

protected:
    PinDrive IoSelOutputDrive(int gpio) { return Core::OutputDrive(gpio); }

public:

    uint32_t ReadWord(uint32_t addr) override {
        if (TouchesTail(addr - this->MmioBase())) return this->ReadWordAsHalves(addr);
        return Core::ReadWord(addr);
    }

    void WriteWord(uint32_t addr, uint32_t value) override {
        if (TouchesTail(addr - this->MmioBase())) {
            this->WriteWordAsHalves(addr, value);
            return;
        }
        Core::WriteWord(addr, value);
    }

    void SaveState(StateWriter& w) override {
        Core::SaveState(w);
        w.Write("podaten", podaten_);
        w.Write("podatl", podatl_);
    }

    void RestoreState(StateReader& r) override {
        Core::RestoreState(r);
        r.Read("podaten", podaten_);
        r.Read("podatl", podatl_);
    }

private:
    static bool TouchesTail(uint32_t off) { return off + 4u > 0x1Cu && off < 0x20u; }

    static constexpr uint32_t kTailPodatEn = 0x1Cu;
    static constexpr uint32_t kTailPodatL  = 0x1Eu;
    static constexpr uint16_t kPioenMask   = 0x000Fu;

    uint16_t podaten_ = 0, podatl_ = 0;
};

}
