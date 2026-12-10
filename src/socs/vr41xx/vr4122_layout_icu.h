#pragma once

#include "vr41xx_icu_impl.h"

#include <cerfcore/state/state_stream.h>

#include <cstdint>
#include <string_view>

namespace cerfcore {

inline constexpr cerf_vr41xx_icu_detail::Vr41xxIcuModel kVr4122LayoutIcuModel = {
    0x0F000080u,
    0x20u,
    0x0F0000A0u,
    0x20u,
    0x120Fu,
    0x000Bu,
    0x0000u,
    0x1B0Fu,
    0x0000u,
    0x0000u,
    0x0000u,
    0xBFFFu,
    0x0800u,
    0x03FBu,
    0xFFFFu,
    0x001Fu,
};

template <const std::string_view& Soc>
class Vr4122LayoutIcu : public cerf_vr41xx_icu_detail::Vr41xxIcuBase<Soc, kVr4122LayoutIcuModel> {
    using Base = cerf_vr41xx_icu_detail::Vr41xxIcuBase<Soc, kVr4122LayoutIcuModel>;

public:
    using Base::Base;

    uint16_t ReadHalf(uint32_t addr) override {
        if (IsAbsent(addr - this->MmioBase()))
            this->HaltUnsupportedAccess("VR4122-layout ICU absent register", addr, 0);
        return Base::ReadHalf(addr);
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        if (IsAbsent(addr - this->MmioBase()))
            this->HaltUnsupportedAccess("VR4122-layout ICU absent register", addr, value);
        Base::WriteHalf(addr, value);
    }

protected:
    uint16_t ReadHalf2Ext(uint32_t off) override {
        switch (off) {
            case kOffPciint: case kOffCsiint: case kOffBcuint: return 0;
            case kOffScuint: return this->ScuLevelLocked() ? kScuInt0 : 0u;
            case kOffMpci: return mpci_;
            case kOffMscu: return mscu_;
            case kOffMcsi: return mcsi_;
            case kOffMbcu: return mbcu_;
            default: return Base::ReadHalf2Ext(off);
        }
    }

    void WriteHalf2Ext(uint32_t off, uint16_t value) override {
        switch (off) {
            case kOffPciint: case kOffScuint: case kOffCsiint: case kOffBcuint: return;
            case kOffMpci: mpci_ = static_cast<uint16_t>(value & kMpciWritable); return;
            case kOffMscu: mscu_ = static_cast<uint16_t>(value & kMscuWritable); return;
            case kOffMcsi: mcsi_ = static_cast<uint16_t>(value & kMcsiWritable); return;
            case kOffMbcu: mbcu_ = static_cast<uint16_t>(value & kMbcuWritable); return;
            default: Base::WriteHalf2Ext(off, value); return;
        }
    }

    void ApplyResetExtLocked() override { mpci_ = mscu_ = mcsi_ = mbcu_ = 0; }

    uint16_t Sysint2ExtLocked() const override {
        return (this->ScuLevelLocked() && (mscu_ & kScuInt0) != 0u) ? kS2Scu : 0u;
    }

    void SaveStateExtLocked(StateWriter& w) override {
        w.Write("mpci", mpci_); w.Write("mscu", mscu_); w.Write("mcsi", mcsi_); w.Write("mbcu", mbcu_);
    }

    void RestoreStateExtLocked(StateReader& r) override {
        r.Read("mpci", mpci_); r.Read("mscu", mscu_); r.Read("mcsi", mcsi_); r.Read("mbcu", mbcu_);
    }

private:
    static constexpr uint32_t kOffPciint    = 0x0Cu;
    static constexpr uint32_t kOffScuint    = 0x0Eu;
    static constexpr uint32_t kOffCsiint    = 0x10u;
    static constexpr uint32_t kOffMpci      = 0x12u;
    static constexpr uint32_t kOffMscu      = 0x14u;
    static constexpr uint32_t kOffMcsi      = 0x16u;
    static constexpr uint32_t kOffBcuint    = 0x18u;
    static constexpr uint32_t kOffMbcu      = 0x1Au;
    static constexpr uint16_t kMpciWritable = 0x0001u;
    static constexpr uint16_t kMscuWritable = 0x0001u;
    static constexpr uint16_t kScuInt0      = 0x0001u;
    static constexpr uint16_t kS2Scu        = 0x0080u;
    static constexpr uint16_t kMcsiWritable = 0x007Fu;
    static constexpr uint16_t kMbcuWritable = 0x0001u;

    static bool IsAbsent(uint32_t off) {
        return off == 0x02u || off == 0x04u || off == 0x06u ||
               off == 0x0Eu || off == 0x10u || off == 0x12u;
    }

    uint16_t mpci_ = 0, mscu_ = 0, mcsi_ = 0, mbcu_ = 0;
};

}
