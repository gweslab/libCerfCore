#pragma once

#include <cerfcore/peripherals/peripheral_base.h>

#include "../../core/board_parts.h"
#include "../peripheral_dispatcher.h"
#include "nec_upd89041_part_id.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>

#include <cstdint>
#include <utility>

namespace cerfcore {

namespace cerf_nec_upd89041_detail {

enum class UnitWidth : uint8_t { kByte, kWord, kHalf, kHalfAndWord, kPerWidth };

template <class Unit, UnitWidth kWidth = UnitWidth::kWord>
class NecUpd89041Unit : public Peripheral {
public:
    template <class... UnitArgs>
    explicit NecUpd89041Unit(CerfEmulator& emu, UnitArgs&&... unit_args)
        : Peripheral(emu), unit_(std::forward<UnitArgs>(unit_args)...) {}

    bool ShouldRegister() override { return emu_.Get<BoardParts>().Has(PartId::NecUpd89041); }

    void OnReady() override {
        emu_.Get<PeripheralDispatcher>().Register(this);
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
            if (kind != ResetLineKind::Rtc) return;
            unit_.PowerOn();
            Changed();
        });
    }

    uint32_t MmioBase() const override { return kCompanionBase + Unit::kBlockOffset; }
    uint32_t MmioSize() const override { return Unit::kBlockBytes; }

    uint32_t ReadWord(uint32_t addr) override {
        if constexpr (kWordAccess) return Read("ReadWord", addr, false);
        else                       return Peripheral::ReadWord(addr);
    }

    void WriteWord(uint32_t addr, uint32_t value) override {
        if constexpr (kWordAccess) Write("WriteWord", addr, value, false);
        else                       Peripheral::WriteWord(addr, value);
    }

    uint16_t ReadHalf(uint32_t addr) override {
        if constexpr (kHalfAccess) return static_cast<uint16_t>(Read("ReadHalf", addr, true));
        else                       return Peripheral::ReadHalf(addr);
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        if constexpr (kHalfAccess) Write("WriteHalf", addr, value, true);
        else                       Peripheral::WriteHalf(addr, value);
    }

    uint8_t ReadByte(uint32_t addr) override {
        if constexpr (kWidth == UnitWidth::kByte) return static_cast<uint8_t>(Read("ReadByte", addr, false));
        else                                     return Peripheral::ReadByte(addr);
    }

    void WriteByte(uint32_t addr, uint8_t value) override {
        if constexpr (kWidth == UnitWidth::kByte) Write("WriteByte", addr, value, false);
        else                                     Peripheral::WriteByte(addr, value);
    }

    void SaveState(StateWriter& w) override { unit_.SaveState(w); }
    void RestoreState(StateReader& r) override { unit_.RestoreState(r); }

protected:
    static constexpr uint32_t kCompanionBase = 0x0A000000u;
    static constexpr bool     kWordAccess =
        kWidth == UnitWidth::kWord || kWidth == UnitWidth::kHalfAndWord || kWidth == UnitWidth::kPerWidth;
    static constexpr bool kHalfAccess =
        kWidth == UnitWidth::kHalf || kWidth == UnitWidth::kHalfAndWord || kWidth == UnitWidth::kPerWidth;

    virtual bool OnSignal(typename Unit::Access) { return false; }
    virtual void Changed() {}

    Unit unit_;

private:
    typename Unit::Access UnitRead(uint32_t off, bool half, uint32_t& out) {
        if constexpr (kWidth == UnitWidth::kPerWidth) return half ? unit_.ReadHalf(off, out) : unit_.ReadWord(off, out);
        else                                         return unit_.Read(off, out);
    }

    typename Unit::Access UnitWrite(uint32_t off, uint32_t value, bool half) {
        if constexpr (kWidth == UnitWidth::kPerWidth) {
            return half ? unit_.WriteHalf(off, static_cast<uint16_t>(value)) : unit_.WriteWord(off, value);
        } else if constexpr (kWidth == UnitWidth::kHalf) {
            return unit_.Write(off, static_cast<uint16_t>(value));
        } else if constexpr (kWidth == UnitWidth::kByte) {
            return unit_.Write(off, static_cast<uint8_t>(value));
        } else {
            return unit_.Write(off, value);
        }
    }

    uint32_t Read(const char* op, uint32_t addr, bool half) {
        uint32_t value = 0u;
        if (UnitRead(addr - kCompanionBase, half, value) != Unit::Access::kHandled) HaltUnsupportedAccess(op, addr, 0);
        return value;
    }

    void Write(const char* op, uint32_t addr, uint32_t value, bool half) {
        const typename Unit::Access result = UnitWrite(addr - kCompanionBase, value, half);
        if (result != Unit::Access::kHandled && !OnSignal(result)) HaltUnsupportedAccess(op, addr, value);
        Changed();
    }
};

}

}
