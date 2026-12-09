#pragma once

#include "../reg_window_impl.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/state/state_stream.h>
#include <cerfengine/mips/mips_interrupt_channel.h>
#include "../../cpu/mips/mips_core_clock.h"
#include "../../execution/engine_bridge.h"
#include "vr41xx_bcu_board.h"
#include "vr41xx_bcu_regs.h"
#include "vr41xx_dram_chips.h"

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

namespace cerfcore {

template <const std::string_view& Soc, const cerf_reg_window_detail::RegWindowModel& M>
class Vr4122LayoutSdramu : public cerf_reg_window_detail::RegWindowBase<Soc, M> {
    using Base      = cerf_reg_window_detail::RegWindowBase<Soc, M>;
    using ReadKind  = cerf_reg_window_detail::ReadKind;
    using WriteKind = cerf_reg_window_detail::WriteKind;

    static constexpr uint32_t kOffSdramMode     = 0x00u;
    static constexpr uint32_t kOffSdramCnt      = 0x02u;
    static constexpr uint32_t kRefreshCntSlot   = 0x04u / 2u;
    static constexpr uint32_t kRefreshCountSlot = 0x06u / 2u;
    static constexpr uint32_t kOffRamSize       = 0x08u;
    static constexpr uint32_t kRamSizeSlot      = kOffRamSize / 2u;
    static constexpr uint32_t kBanks            = 4u;
    static constexpr bool     kHasRamSize       = M.reg[kRamSizeSlot].write == WriteKind::kStored;
    static constexpr bool     kHasRefreshCount  = M.reg[kRefreshCountSlot].read == ReadKind::kSampled;

public:
    using Base::Base;

    void OnReady() override {
        if constexpr (kHasRamSize) dbus32_ = this->emu_.template Get<Vr41xxBcuBoard>().Dbus32();
        if constexpr (kHasRefreshCount) {
            core_clock_ = &this->emu_.template Get<MipsCoreClock>();
            channel_    = &this->emu_.template Get<EngineBridge>().Engine().template Get<cerfengine::MipsInterruptChannel>();
        }
        Base::OnReady();
        if constexpr (kHasRamSize) CheckDecode();
        if constexpr (kHasRefreshCount) AnchorRefresh(kRefreshCountReset);
    }

    void SaveState(StateWriter& w) override {
        Base::SaveState(w);
        if constexpr (kHasRefreshCount) {
            w.Write("refresh_count", RefreshCount());
            w.Write("refresh_phase", (VtCycles() - refresh_anchor_) % core_clock_->CyclesPerTclkCounterTick());
        }
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        const uint32_t off = addr - M.base;
        if (off == kOffSdramMode && Stored(off) && !vr41xx_bcu::LtmodeDefined(value))
            this->HaltUnsupportedAccess("SDRAMMODEREG write with an RFU LTMODE", addr, value);
        if (off == kOffSdramCnt && Stored(off) && !vr41xx_bcu::SdramCntDefined(value))
            this->HaltUnsupportedAccess("SDRAMCNTREG write with an RFU TRC/TDAL/TRCD", addr, value);
        if constexpr (kHasRamSize) {
            if (off == kOffRamSize && !RamSizeDefined(value, dbus32_))
                this->HaltUnsupportedAccess("RAMSIZEREG write with an RFU or ascending SIZE encoding", addr, value);
        }
        Base::WriteHalf(addr, value);
    }

    void RestoreState(StateReader& r) override {
        Base::RestoreState(r);
        if constexpr (kHasRefreshCount) {
            r.Read("refresh_count", restore_count_);
            r.Read("refresh_phase", restore_phase_);
        }
        if constexpr (kHasRamSize) {
            const uint16_t ramsize = this->StoredReg(kRamSizeSlot);
            if (!RamSizeDefined(ramsize, dbus32_))
                r.Reject("Vr4122LayoutSdramu: RAMSIZEREG 0x%04X is not valid at DBUS32 %s", ramsize,
                         dbus32_ ? "high" : "low");
            const std::string why = DecodeMismatch(ramsize);
            if (!why.empty()) r.Reject("%s", why.c_str());
        }
    }

    void PostRestore() override {
        if constexpr (kHasRefreshCount) {
            refresh_start_  = restore_count_;
            refresh_anchor_ = VtCycles() - restore_phase_;
        }
    }

protected:
    uint16_t SampleRegister(uint32_t i, uint32_t addr) override {
        if constexpr (kHasRefreshCount) {
            if (i == kRefreshCountSlot) return RefreshCount();
        }
        return Base::SampleRegister(i, addr);
    }

    void WriteHooked(uint32_t i, uint32_t addr, uint16_t value) override {
        if constexpr (kHasRefreshCount) {
            if (i == kRefreshCountSlot) {
                AnchorRefresh(value);
                return;
            }
        }
        Base::WriteHooked(i, addr, value);
    }

    void BeforeStore(uint32_t i, uint16_t value) override {
        (void)value;
        if constexpr (kHasRefreshCount) {
            if (i == kRefreshCntSlot) FoldRefresh();
        }
    }

    const char* RegStateName(uint32_t i) const override {
        (void)i;
        return "sdramu_reg";
    }

    uint16_t ResetValue(uint32_t i, bool rtc) const override {
        if constexpr (kHasRamSize) {
            if (i == kRamSizeSlot) return dbus32_ ? kRamSizeReset32 : kRamSizeReset16;
        }
        return Base::ResetValue(i, rtc);
    }

    void AfterStore(uint32_t i) override {
        if constexpr (kHasRamSize) {
            if (i == kRamSizeSlot) CheckDecode();
        }
    }

    void AfterReset() override {
        if constexpr (kHasRamSize) CheckDecode();
        if constexpr (kHasRefreshCount) AnchorRefresh(kRefreshCountReset);
    }

private:
    static constexpr uint16_t kRamSizeReset16    = 0x4444u;
    static constexpr uint16_t kRamSizeReset32    = 0x5555u;
    static constexpr uint16_t kRefreshCountReset = 0x0001u;

    static constexpr uint16_t CountAfter(uint16_t start, uint16_t interval, uint64_t ticks) {
        if (ticks < start) return static_cast<uint16_t>(start - ticks);
        if (interval == 0u) return 0u;
        return static_cast<uint16_t>(interval - (ticks - start) % interval);
    }

    uint64_t VtCycles() const { return channel_->CyclesOutsideSuspend(); }

    uint64_t RefreshTicks() const {
        return (VtCycles() - refresh_anchor_) / core_clock_->CyclesPerTclkCounterTick();
    }

    uint16_t RefreshCount() const {
        return CountAfter(refresh_start_, this->StoredReg(kRefreshCntSlot), RefreshTicks());
    }

    void FoldRefresh() {
        const uint64_t ticks = RefreshTicks();
        refresh_start_ = CountAfter(refresh_start_, this->StoredReg(kRefreshCntSlot), ticks);
        refresh_anchor_ += ticks * core_clock_->CyclesPerTclkCounterTick();
    }

    void AnchorRefresh(uint16_t start) {
        refresh_start_  = start;
        refresh_anchor_ = VtCycles();
    }

    static constexpr bool Stored(uint32_t off) { return M.reg[off / 2u].write == WriteKind::kStored; }

    static constexpr uint16_t SizeCode(uint16_t ramsize, uint32_t bank) {
        return static_cast<uint16_t>((ramsize >> (bank * 4u)) & 0x7u);
    }

    static constexpr bool RamSizeDefined(uint16_t value, bool dbus32) {
        const uint16_t largest = dbus32 ? 5u : 4u;
        for (uint32_t bank = 0u; bank < kBanks; ++bank) {
            const uint16_t size = SizeCode(value, bank);
            if (size < 2u || size > largest) return false;
            if (bank > 0u && size > SizeCode(value, bank - 1u)) return false;
        }
        return true;
    }

    static constexpr uint32_t BankBytes(uint16_t ramsize, uint32_t bank) {
        return 0x00800000u << (SizeCode(ramsize, bank) - 2u);
    }

    std::string DecodeMismatch(uint16_t ramsize) const {
        const std::string why = this->emu_.template Get<Vr41xxDramChips>().Mismatch({
            [](uint32_t) { return true; },
            [ramsize](uint32_t bank, std::string&) { return BankBytes(ramsize, bank); },
            true,
        });
        if (why.empty()) return {};
        char buf[32];
        std::snprintf(buf, sizeof(buf), "RAMSIZEREG 0x%04X: ", ramsize);
        return buf + why;
    }

    void CheckDecode() const {
        const std::string why = DecodeMismatch(this->StoredReg(kRamSizeSlot));
        if (!why.empty()) this->emu_.template Get<Fatal>().Die("Vr4122LayoutSdramu: %s", why.c_str());
    }

    bool                             dbus32_         = false;
    MipsCoreClock*                   core_clock_     = nullptr;
    cerfengine::MipsInterruptChannel* channel_       = nullptr;
    uint64_t                         refresh_anchor_ = 0u;
    uint16_t                         refresh_start_  = 0u;
    uint16_t                         restore_count_  = 0u;
    uint64_t                         restore_phase_  = 0u;
};

}
