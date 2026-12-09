#pragma once

#include "vr41xx_bcu_impl.h"

#include <cerfcore/core/cerf_emulator.h>
#include "vr41xx_bcu_board.h"
#include "vr41xx_bcu_regs.h"
#include "vr41xx_div_mode_clock_state.h"

#include <cstdint>
#include <string_view>

namespace cerfcore {

namespace cerf_vr4122_layout_bcu_detail {

constexpr uint32_t kIoSpaceBase = 0x0A000000u;
constexpr uint32_t kIoSpaceEnd  = 0x0E000000u;

}

template <const std::string_view& Soc, const cerf_reg_window_detail::RegWindowModel& M, uint16_t kRid>
class Vr4122LayoutBcu
    : public cerf_vr41xx_bcu_detail::Vr41xxBcuWindow<Soc, M, cerf_vr4122_layout_bcu_detail::kIoSpaceBase,
                                                     cerf_vr4122_layout_bcu_detail::kIoSpaceEnd, false, false> {
    using Base = cerf_vr41xx_bcu_detail::Vr41xxBcuWindow<Soc, M, cerf_vr4122_layout_bcu_detail::kIoSpaceBase,
                                                         cerf_vr4122_layout_bcu_detail::kIoSpaceEnd, false, false>;
    using WriteKind = cerf_reg_window_detail::WriteKind;

    static constexpr uint32_t kOffCnt1        = 0x00u;
    static constexpr uint16_t kCnt1PageSize   = 0x3000u;
    static constexpr uint32_t kOffRomSize     = 0x04u;
    static constexpr uint32_t kOffCnt3        = 0x16u;
    static constexpr uint16_t kCnt3WritesOne  = 0x0800u;
    static constexpr uint16_t kCnt3Io32       = 0x0080u;
    static constexpr uint16_t kCnt3Dbus32Only = 0x3080u;
    static constexpr uint32_t kRevIdSlot      = vr41xx_bcu::kOffRevId / 2u;
    static constexpr uint32_t kClkSpeedSlot   = vr41xx_bcu::kOffClkSpeed / 2u;
    static constexpr uint32_t kCnt3Slot       = kOffCnt3 / 2u;
    static constexpr bool     kHasCnt3        = M.reg[kCnt3Slot].write == WriteKind::kStored;

public:
    using Base::Base;

    void OnReady() override {
        board_ = this->emu_.template TryGet<Vr41xxBcuBoard>();
        Base::OnReady();
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        if constexpr (kHasCnt3) {
            if (addr - M.base == kOffCnt3)
                value = vr41xx_bcu::Dbus32OnlyWrite(value, this->StoredReg(kCnt3Slot), kCnt3Dbus32Only, Dbus32());
        }
        Base::WriteHalf(addr, value);
    }

    void RestoreState(StateReader& r) override {
        Base::RestoreState(r);
        if constexpr (kHasCnt3) {
            const uint16_t cnt3 = this->StoredReg(kCnt3Slot);
            if (!Dbus32() && (cnt3 & kCnt3Dbus32Only) != (M.reg[kCnt3Slot].reset & kCnt3Dbus32Only))
                r.Reject("Vr4122LayoutBcu: BCUCNTREG3 0x%04X sets EXT_ROMCS/IO32 that DBUS32 low cannot set", cnt3);
        }
    }

protected:
    const char* EncodingRejected(uint32_t off, uint16_t value) const override {
        if (off == kOffCnt1 && (value & kCnt1PageSize) == kCnt1PageSize)
            return "BCUCNTREG1 write with the RFU PAGESIZE encoding 11";
        if (off == kOffRomSize && Stored(off) && !RomSizeDefined(value))
            return "ROMSIZEREG write with an RFU SIZE encoding";
        if (off == kOffCnt3 && Stored(off)) {
            if ((value & kCnt3WritesOne) == 0u) return "BCUCNTREG3 write clears D11, which is written 1";
            if (!vr41xx_bcu::ExtRomcsDefined(value)) return "BCUCNTREG3 write with the RFU EXT_ROMCS encoding 01";
        }
        return nullptr;
    }

    uint16_t SampleRegister(uint32_t i, uint32_t addr) override {
        if (i == kRevIdSlot) return RevIdReg(addr);
        if (i == kClkSpeedSlot) return this->emu_.template Get<Vr41xxDivModeClockState>().ClkSpeedReg();
        return Base::SampleRegister(i, addr);
    }

    bool BusSpaceSixteenBit() const override {
        if constexpr (!kHasCnt3) {
            return false;
        } else {
            return !(Dbus32() && (this->StoredReg(kCnt3Slot) & kCnt3Io32) != 0u);
        }
    }

private:
    static constexpr bool Stored(uint32_t off) { return M.reg[off / 2u].write == WriteKind::kStored; }

    static constexpr bool RomSizeDefined(uint16_t value) {
        for (uint32_t shift = 0u; shift < 16u; shift += 4u) {
            const uint16_t size = static_cast<uint16_t>((value >> shift) & 0x7u);
            if (size == 0u || size > 5u) return false;
        }
        return true;
    }

    bool Dbus32() const { return this->emu_.template Get<Vr41xxBcuBoard>().Dbus32(); }

    uint16_t RevIdReg(uint32_t addr) const {
        if (board_ == nullptr) return kRid;
        const auto rev = board_->Revision();
        if (!rev) this->HaltUnsupportedAccess("REVIDREG ReadHalf on a board with no stated revision", addr, 0u);
        return static_cast<uint16_t>(kRid | ((rev->major & 0xFu) << 8) | (rev->minor & 0xFu));
    }

    const Vr41xxBcuBoard* board_ = nullptr;
};

}
