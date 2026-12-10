#include <cerfcore/peripherals/peripheral_base.h>

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>
#include "../../core/board_parts.h"
#include "../peripheral_dispatcher.h"
#include "casio_phone_line_1_part_id.h"

#include <cstdint>

namespace cerfcore {

namespace {

constexpr uint32_t kBase = 0x14008000u;
constexpr uint32_t kSize = 0x1000u;

constexpr uint32_t kOffSelect   = 0x000u;
constexpr uint32_t kOffIntr     = 0x002u;
constexpr uint32_t kOffClaim    = 0x004u;
constexpr uint32_t kOffModuleId = 0x008u;
constexpr uint32_t kOffReg0A    = 0x00Au;
constexpr uint32_t kOffReg404   = 0x404u;

constexpr uint16_t kSelectIdle        = 0x4000u;
constexpr uint16_t kSelectDriverOwned = 0x1F07u;
constexpr uint16_t kEnableMask        = 0x0700u;
constexpr uint16_t kSource0Status     = 0x0001u;
constexpr uint16_t kClaimLine         = 0x0001u;
constexpr uint16_t kModuleIdNone      = 0x0000u;
constexpr uint16_t kReg0ABit1         = 0x0002u;
constexpr uint16_t kReg404Bit9        = 0x0200u;
constexpr uint16_t kReg404Bit10       = 0x0400u;

class CasioModemSocket : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override { return emu_.Get<BoardParts>().Has(PartId::CasioPhoneLine1); }

    void OnReady() override {
        emu_.Get<PeripheralDispatcher>().Register(this);
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) {
            enable_ = 0u;
            claim_  = 0u;
            select_ = kSelectIdle;
            reg404_ = 0u;
        });
    }

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kSize; }

    uint16_t ReadHalf(uint32_t addr) override {
        switch (addr - kBase) {
            case kOffSelect:   return select_;
            case kOffIntr:     return enable_;
            case kOffClaim:    return claim_;
            case kOffModuleId: return kModuleIdNone;
            case kOffReg0A:    return 0u;
            case kOffReg404:   return reg404_;
            default:           return Peripheral::ReadHalf(addr);
        }
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        switch (addr - kBase) {
            case kOffSelect: {
                const uint16_t others = static_cast<uint16_t>(~kSelectDriverOwned);
                if ((value & others) != (select_ & others)) HaltUnsupportedAccess("WriteHalf", addr, value);
                select_ = static_cast<uint16_t>((select_ & others) | (value & kSelectDriverOwned));
                return;
            }
            case kOffIntr:
                Accept(addr, value, kEnableMask | kSource0Status);
                enable_ = static_cast<uint16_t>(value & kEnableMask);
                return;
            case kOffClaim:
                Accept(addr, value, kClaimLine);
                claim_ = static_cast<uint16_t>(value & kClaimLine);
                return;
            case kOffReg0A:  Accept(addr, value, kReg0ABit1); return;
            case kOffReg404:
                Accept(addr, value, kReg404Bit9 | kReg404Bit10);
                reg404_ = value;
                return;
            default:         Peripheral::WriteHalf(addr, value); return;
        }
    }

    void SaveState(StateWriter& w) override {
        w.Write("enable", enable_);
        w.Write("claim", claim_);
        w.Write("select", select_);
        w.Write("reg404", reg404_);
    }

    void RestoreState(StateReader& r) override {
        r.Read("enable", enable_);
        r.Read("claim", claim_);
        r.Read("select", select_);
        r.Read("reg404", reg404_);
    }

private:
    void Accept(uint32_t addr, uint16_t value, uint16_t writable) {
        if ((value & static_cast<uint16_t>(~writable)) != 0u) HaltUnsupportedAccess("WriteHalf", addr, value);
    }

    uint16_t enable_ = 0u;
    uint16_t claim_  = 0u;
    uint16_t select_ = kSelectIdle;
    uint16_t reg404_ = 0u;
};

}

REGISTER_SERVICE(CasioModemSocket);

}
