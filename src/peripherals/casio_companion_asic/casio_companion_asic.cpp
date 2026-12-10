#include <cerfcore/peripherals/peripheral_base.h>

#include "casio_companion_asic_board.h"
#include "casio_companion_pc_card.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>
#include "../../boards/casio_jx530/casio_jx530_pcmcia_controller_part_id.h"
#include "../../boards/casio_tomcat/casio_tomcat_pcmcia_controller_part_id.h"
#include "../../core/board_parts.h"
#include "../peripheral_dispatcher.h"

#include <atomic>
#include <cstdint>
#include <mutex>

namespace cerfcore {

namespace {

constexpr uint32_t kBase = 0x1400A000u;
constexpr uint32_t kSize = 0x800u;

constexpr uint32_t kOffStrap   = 0x14u;
constexpr uint32_t kOffButtons = 0x10u;
constexpr uint32_t kOffVdet    = 0x12u;
constexpr uint32_t kOffReg16   = 0x016u;
constexpr uint32_t kOffReg18   = 0x018u;

constexpr uint32_t kOffReg0E      = 0x00Eu;
constexpr uint16_t kReg0EWritable = 0x000Fu;
constexpr uint16_t kButtonLines   = 0x000Fu;

constexpr uint32_t kOffCtrl0 = 0x000u;
constexpr uint32_t kOffCtrl2 = 0x002u;
constexpr uint32_t kOffCtrl6 = 0x006u;
constexpr uint16_t kCtrl0Writable = 0x000Fu;
constexpr uint16_t kCtrl2Writable = 0x0003u;
constexpr uint16_t kCtrl6Writable = 0x0001u;

constexpr uint16_t kCtrl0Vcc = 0x000Cu;

constexpr uint16_t kCtrl2Reset    = 0x0001u;
constexpr uint16_t kCtrl2RegSpace = 0x0002u;

constexpr uint32_t kOffStatus = 0x004u;

constexpr uint32_t kOffInit08 = 0x008u;
constexpr uint32_t kOffInit0A = 0x00Au;
constexpr uint32_t kOffInit0C = 0x00Cu;

constexpr uint16_t kStrapWritable = 0x0001u;

class CasioCompanionAsic : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override {
        const BoardParts& parts = emu_.Get<BoardParts>();
        return parts.Has(PartId::CasioTomcatPcmciaController) || parts.Has(PartId::CasioJx530PcmciaController);
    }

    void OnReady() override {
        emu_.Get<PeripheralDispatcher>().Register(this);
        emu_.Get<CasioCompanionAsicBoard>().RegisterLaunchButtonsListener([this] { PublishLaunchWake(); });
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) {
            ctrl0_       = 0u;
            ctrl2_       = 0u;
            ctrl6_       = 0u;
            card_access_ = 0u;
            SetWakeEnable(0u);
        });
    }

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kSize; }

    uint16_t ReadHalf(uint32_t addr) override {
        const auto& board = emu_.Get<CasioCompanionAsicBoard>();
        switch (addr - kBase) {
            case kOffCtrl0:   return ctrl0_;
            case kOffCtrl2:   return ctrl2_;
            case kOffStatus:  return emu_.Get<CasioCompanionPcCard>().StatusReg();
            case kOffCtrl6:   return ctrl6_;
            case kOffReg0E:   return reg0e_.load(std::memory_order_acquire);
            case kOffButtons: return static_cast<uint16_t>(kButtonLines & ~board.LaunchButtonsHeld());
            case kOffVdet:    return board.VdetLines();
            case kOffStrap:   return static_cast<uint16_t>(board.StrapPins() | card_access_);
            case kOffReg16:
                if (const auto v = board.Status16()) return *v;
                return Peripheral::ReadHalf(addr);
            case kOffReg18:
                if (const auto v = board.Status18()) return *v;
                return Peripheral::ReadHalf(addr);
            default: return Peripheral::ReadHalf(addr);
        }
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        switch (addr - kBase) {
            case kOffCtrl0:
                ctrl0_ = Accept(addr, value, kCtrl0Writable);
                emu_.Get<CasioCompanionPcCard>().SetSocketPower((ctrl0_ & kCtrl0Vcc) == kCtrl0Vcc);
                return;
            case kOffCtrl2: {
                ctrl2_     = Accept(addr, value, kCtrl2Writable);
                auto& card = emu_.Get<CasioCompanionPcCard>();
                card.SetRegSpace((ctrl2_ & kCtrl2RegSpace) != 0u);
                card.SetResetStrobe((ctrl2_ & kCtrl2Reset) != 0u);
                return;
            }
            case kOffCtrl6: ctrl6_ = Accept(addr, value, kCtrl6Writable); return;
            case kOffReg0E: SetWakeEnable(Accept(addr, value, kReg0EWritable)); return;
            case kOffInit08:
            case kOffInit0A:
            case kOffInit0C:
                if (value != 0u) HaltUnsupportedAccess("WriteHalf", addr, value);
                return;
            case kOffStrap: {
                const uint16_t strap = emu_.Get<CasioCompanionAsicBoard>().StrapPins();
                if ((value & strap) != strap) HaltUnsupportedAccess("WriteHalf clears the strap", addr, value);
                card_access_ = Accept(addr, value, kStrapWritable | strap) & kStrapWritable;
                return;
            }
            default: Peripheral::WriteHalf(addr, value); return;
        }
    }

    void SaveState(StateWriter& w) override {
        w.Write("ctrl0", ctrl0_);
        w.Write("ctrl2", ctrl2_);
        w.Write("ctrl6", ctrl6_);
        w.Write("reg0e", reg0e_.load(std::memory_order_acquire));
        w.Write("card_access", card_access_);
    }

    void RestoreState(StateReader& r) override {
        r.Read("ctrl0", ctrl0_);
        r.Read("ctrl2", ctrl2_);
        r.Read("ctrl6", ctrl6_);
        uint16_t reg0e = 0u;
        r.Read("reg0e", reg0e);
        reg0e_.store(reg0e, std::memory_order_release);
        r.Read("card_access", card_access_);
    }

private:
    uint16_t Accept(uint32_t addr, uint16_t value, uint16_t writable) {
        if ((value & ~writable) != 0u) HaltUnsupportedAccess("WriteHalf", addr, value);
        return value;
    }

    void SetWakeEnable(uint16_t bits) {
        reg0e_.store(bits, std::memory_order_release);
        PublishLaunchWake();
    }

    void PublishLaunchWake() {
        std::lock_guard<std::mutex> lk(wake_mtx_);
        auto& board = emu_.Get<CasioCompanionAsicBoard>();
        board.DriveLaunchWake((reg0e_.load(std::memory_order_acquire) & board.LaunchButtonsHeld()) != 0u);
    }

    uint16_t              ctrl0_       = 0u;
    uint16_t              ctrl2_       = 0u;
    uint16_t              ctrl6_       = 0u;
    std::atomic<uint16_t> reg0e_{0u};
    uint16_t              card_access_ = 0u;
    std::mutex            wake_mtx_;
};

}

REGISTER_SERVICE(CasioCompanionAsic);

}
