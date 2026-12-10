#include <cerfcore/peripherals/peripheral_base.h>

#include "../../core/board_parts.h"
#include "../peripheral_dispatcher.h"
#include "nec_upd89041_interrupts.h"
#include "nec_upd89041_nand_engine.h"
#include "nec_upd89041_part_id.h"
#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/cpu/emulated_memory.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>

#include <cstdint>

namespace cerfcore {

namespace {

constexpr uint32_t kBase           = 0x0A001CC0u;
constexpr uint32_t kSize           = 0x3Cu;
constexpr uint32_t kStreamBase     = 0x0A00B000u;
constexpr uint32_t kOffOwnership   = 0x00u;
constexpr uint32_t kOffConfig      = 0x04u;
constexpr uint32_t kOffStart       = 0x10u;
constexpr uint32_t kOffMode        = 0x14u;
constexpr uint32_t kOffLength      = 0x18u;
constexpr uint32_t kOffAddress     = 0x1Cu;
constexpr uint32_t kOffState       = 0x34u;
constexpr uint32_t kConfigTail     = 0x200u;
constexpr uint32_t kConfigPage     = 0x201u;
constexpr uint32_t kModeRead       = 4u;
constexpr uint32_t kStateArmed     = 3u;
constexpr uint32_t kStateDone      = 1u;
constexpr uint32_t kMaxTransfer    = 528u;

class NecUpd89041NandDma : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override { return emu_.Get<BoardParts>().Has(PartId::NecUpd89041); }

    void OnReady() override {
        engine_     = &emu_.Get<NecUpd89041NandEngine>();
        interrupts_ = &emu_.Get<NecUpd89041Interrupts>();
        interrupts_->RegisterSourceWordWriteListener(NecUpd89041Interrupts::kSourceNandDmaOff, [this] {
            dma_off_raised_ = 0u;
            DriveOutputs();
        });
        emu_.Get<PeripheralDispatcher>().Register(this);
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
            if (kind == ResetLineKind::Rtc) PowerOn();
        });
    }

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kSize; }

    uint32_t ReadWord(uint32_t addr) override {
        if (addr - kBase == kOffStart) return 0u;
        HaltUnsupportedAccess("NAND DMA ReadWord", addr, 0);
    }

    void WriteWord(uint32_t addr, uint32_t value) override {
        switch (addr - kBase) {
            case kOffOwnership:
                if (value > 1u) break;
                if (ownership_ == 1u && value == 0u && engine_->TransferEngineEnabled()) dma_off_raised_ = 1u;
                ownership_ = value;
                DriveOutputs();
                return;
            case kOffConfig:
                if (value != kConfigTail && value != kConfigPage) break;
                config_ = value;
                return;
            case kOffMode:
                if (value != kModeRead) break;
                mode_ = value;
                return;
            case kOffLength:
                if (value == 0u || value > kMaxTransfer || (value & 3u) != 0u) break;
                length_ = value;
                return;
            case kOffAddress:
                address_ = value;
                return;
            case kOffState:
                if (value != kStateArmed && value != kStateDone) break;
                state_ = value;
                return;
            case kOffStart:
                if (value != 1u || ownership_ != 1u || mode_ != kModeRead || state_ != kStateArmed || length_ == 0u)
                    break;
                Transfer(addr);
                return;
            default: break;
        }
        HaltUnsupportedAccess("NAND DMA WriteWord", addr, value);
    }

    void SaveState(StateWriter& w) override {
        w.Write("ownership", ownership_);
        w.Write("config", config_);
        w.Write("mode", mode_);
        w.Write("length", length_);
        w.Write("address", address_);
        w.Write("state", state_);
        w.Write("dma_off_raised", dma_off_raised_);
    }

    void RestoreState(StateReader& r) override {
        r.Read("ownership", ownership_);
        r.Read("config", config_);
        r.Read("mode", mode_);
        r.Read("length", length_);
        r.Read("address", address_);
        r.Read("state", state_);
        r.Read("dma_off_raised", dma_off_raised_);
    }

    void PostRestore() override { DriveOutputs(); }

private:
    void PowerOn() {
        ownership_ = config_ = mode_ = length_ = address_ = state_ = dma_off_raised_ = 0u;
        DriveOutputs();
    }

    void DriveOutputs() {
        interrupts_->PublishSource(NecUpd89041Interrupts::kSourceNandDmaOff, [this] { return dma_off_raised_ != 0u; });
    }

    void Transfer(uint32_t addr) {
        uint8_t bytes[kMaxTransfer];
        for (uint32_t done = 0; done < length_; done += 4u)
            cerf::le::Put32(bytes + done, engine_->StreamReadWord(kStreamBase + done));
        if (emu_.Get<EmulatedMemory>().TryCopyIn(address_, bytes, length_) != length_)
            HaltUnsupportedAccess("NAND DMA destination is not writable memory", addr, address_);
    }

    NecUpd89041NandEngine* engine_     = nullptr;
    NecUpd89041Interrupts* interrupts_ = nullptr;
    uint32_t dma_off_raised_ = 0u;
    uint32_t ownership_ = 0u;
    uint32_t config_    = 0u;
    uint32_t mode_      = 0u;
    uint32_t length_    = 0u;
    uint32_t address_   = 0u;
    uint32_t state_     = 0u;
};

}

REGISTER_SERVICE(NecUpd89041NandDma);

}
