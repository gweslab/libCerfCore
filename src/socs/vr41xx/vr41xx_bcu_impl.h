#pragma once

#include "vr41xx_bcu_boot_write.h"
#include "vr41xx_bcu_regs.h"
#include "vr41xx_bus_error.h"
#include "../reg_window_impl.h"

#include <cerfcore/core/fatal.h>
#include "../../peripherals/peripheral_dispatcher.h"

#include <cstdint>
#include <vector>

namespace cerfcore {

namespace cerf_vr41xx_bcu_detail {

using cerf_reg_window_detail::ReadKind;
using cerf_reg_window_detail::RegSpec;
using cerf_reg_window_detail::RegWindowBase;
using cerf_reg_window_detail::RegWindowModel;
using cerf_reg_window_detail::WriteKind;

constexpr bool WritableAndWrite0Disjoint(const RegWindowModel& m) {
    for (uint32_t i = 0; i < m.num_regs; ++i) {
        if ((m.reg[i].wmask & m.reg[i].fatal_on_set) != 0u) return false;
    }
    return true;
}

constexpr bool WritableAndWrite0Partition(const RegWindowModel& m, uint32_t off) {
    const RegSpec& r = m.reg[off / 2u];
    return (r.wmask & r.fatal_on_set) == 0u && (r.wmask | r.fatal_on_set) == 0xFFFFu;
}

template <const std::string_view& Soc, const RegWindowModel& M,
          uint32_t kBusSpaceBase = vr41xx_bcu::kLcdSpaceBase, uint32_t kBusSpaceEnd = vr41xx_bcu::kLcdSpaceEnd,
          bool kBusSpaceInvertible = true, bool kBusErrorStatus = true>
class Vr41xxBcuWindow : public RegWindowBase<Soc, M> {
    using Base = RegWindowBase<Soc, M>;

public:
    using Base::Base;

    uint16_t ReadHalf(uint32_t addr) override {
        if constexpr (kBusErrorStatus) {
            if (addr - M.base == vr41xx_bcu::kOffErrSt) return this->emu_.template Get<Vr41xxBusError>().ReadStatus();
        }
        return Base::ReadHalf(addr);
    }

    void SaveState(StateWriter& w) override {
        Base::SaveState(w);
        if constexpr (kBusErrorStatus) this->emu_.template Get<Vr41xxBusError>().SaveState(w);
    }

    void PostRestore() override {
        Base::PostRestore();
        if constexpr (kBusErrorStatus) this->emu_.template Get<Vr41xxBusError>().PostRestore();
    }

    void OnReady() override {
        Base::OnReady();
        dispatcher_ = &this->emu_.template Get<PeripheralDispatcher>();
        if constexpr (kBusSpaceInvertible) {
            bus_inversion_ = dispatcher_->InstallDataInversion(kBusSpaceBase, kBusSpaceEnd);
        }
        bus_port_ = dispatcher_->InstallHalfwordPort(kBusSpaceBase, kBusSpaceEnd, BusSpaceSixteenBit());
        UpdateBusSpace();
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        const uint32_t off = addr - M.base;
        if constexpr (kBusErrorStatus) {
            if (off == vr41xx_bcu::kOffErrSt) {
                if ((value & ~vr41xx_bcu::kErrStBerrst) != 0u) {
                    this->HaltUnsupportedAccess("BCUERRSTREG write sets a reserved bit", addr, value);
                }
                this->emu_.template Get<Vr41xxBusError>().WriteStatus(value);
                return;
            }
        }
        if (const char* why = EncodingRejected(off, value)) {
            this->HaltUnsupportedAccess(why, addr, value);
        }
        Base::WriteHalf(addr, value);
        UpdateBusSpace();
    }

    void RestoreState(StateReader& r) override {
        Base::RestoreState(r);
        if constexpr (kBusErrorStatus) this->emu_.template Get<Vr41xxBusError>().RestoreState(r);
        UpdateBusSpace();
    }

protected:
    const char* RegStateName(uint32_t i) const override {
        (void)i;
        return "bcu_reg";
    }

    virtual const char* EncodingRejected(uint32_t off, uint16_t value) const {
        (void)off;
        (void)value;
        return nullptr;
    }

    virtual bool BusSpaceInverted() const { return false; }
    virtual bool BusSpaceSixteenBit() const { return true; }

    void AfterReset() override { UpdateBusSpace(); }

    void UpdateBusSpace() {
        if constexpr (kBusSpaceInvertible) dispatcher_->SetDataInversion(bus_inversion_, BusSpaceInverted());
        dispatcher_->SetHalfwordPort(bus_port_, BusSpaceSixteenBit());
    }

private:
    PeripheralDispatcher*                 dispatcher_    = nullptr;
    PeripheralDispatcher::DataInversionId bus_inversion_ = 0u;
    PeripheralDispatcher::HalfwordPortId  bus_port_      = 0u;
};

template <const std::string_view& Soc, const RegWindowModel& M>
class Vr41xxBcuBase : public Vr41xxBcuWindow<Soc, M> {
    using Base = Vr41xxBcuWindow<Soc, M>;

    static constexpr uint32_t kCnt1Slot = vr41xx_bcu::kOffCnt1 / 2u;
    static constexpr uint32_t kCnt2Slot = vr41xx_bcu::kOffCnt2 / 2u;

    static_assert(M.reg[kCnt1Slot].read == ReadKind::kStored &&
                  M.reg[kCnt1Slot].write == WriteKind::kStored &&
                  (M.reg[kCnt1Slot].wmask & vr41xx_bcu::kCnt1IsamLcd) != 0u &&
                  M.reg[kCnt2Slot].read == ReadKind::kStored &&
                  M.reg[kCnt2Slot].write == WriteKind::kStored &&
                  M.reg[kCnt2Slot].wmask == vr41xx_bcu::kCnt2Gmode,
                  "VR41xx BCU model must store BCUCNTREG1 ISAM/LCD and BCUCNTREG2 GMODE");
    static_assert(WritableAndWrite0Disjoint(M),
                  "VR41xx BCU fatal_on_set bits are write-0 RFU bits, never writable bits");

public:
    using Base::Base;

    void OnReady() override {
        Base::OnReady();
        ApplyEntryWrites();
        this->UpdateBusSpace();
    }

protected:
    virtual std::vector<Vr41xxBcuBootWrite> KernelEntryWrites() const { return {}; }

    bool BusSpaceInverted() const override {
        return (this->StoredReg(kCnt1Slot) & vr41xx_bcu::kCnt1IsamLcd) == 0u &&
               (this->StoredReg(kCnt2Slot) & vr41xx_bcu::kCnt2Gmode) == 0u;
    }

    void AfterReset() override {
        ApplyEntryWrites();
        this->UpdateBusSpace();
    }

private:
    void ApplyEntryWrites() {
        for (const Vr41xxBcuBootWrite& w : KernelEntryWrites()) {
            const uint32_t i = w.offset / 2u;
            if (i < M.num_regs && M.reg[i].read == ReadKind::kFatal &&
                M.reg[i].write == WriteKind::kFatal) {
                continue;
            }
            if (const char* why = this->EncodingRejected(w.offset, w.value)) {
                this->emu_.template Get<Fatal>().Die(
                    "%s: kernel-entry %s (0x%04X at 0x%02X)", typeid(*this).name(), why,
                    w.value, w.offset);
            }
            this->ApplyStoredWrite(w.offset, w.value);
        }
    }

};

}

}
