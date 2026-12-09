#include <cerfcore/peripherals/peripheral_base.h>

#include "../../core/board_parts.h"
#include "../peripheral_dispatcher.h"
#include "nec_upd89041_nand_engine.h"
#include "nec_upd89041_part_id.h"
#include <cerfcore/core/cerf_emulator.h>

#include <cstdint>

namespace cerfcore {

namespace {

class NecUpd89041NandStream : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override { return emu_.Get<BoardParts>().Has(PartId::NecUpd89041); }

    void OnReady() override {
        engine_ = &emu_.Get<NecUpd89041NandEngine>();
        emu_.Get<PeripheralDispatcher>().Register(this);
    }

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kSize; }

    uint32_t ReadWord(uint32_t addr) override { return engine_->StreamReadWord(addr); }

    uint8_t ReadByte(uint32_t addr) override {
        if (addr != kBase) HaltUnsupportedAccess("NAND stream ReadByte", addr, 0);
        return engine_->StreamReadByte(addr);
    }

    void WriteWord(uint32_t addr, uint32_t value) override { engine_->StreamWriteWord(addr, value); }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        if (addr != kBase) HaltUnsupportedAccess("NAND stream WriteHalf", addr, value);
        engine_->StreamWriteHalf(addr, value);
    }

    void WriteByte(uint32_t addr, uint8_t value) override {
        if (addr - kBase > kLastByteLane) HaltUnsupportedAccess("NAND stream WriteByte", addr, value);
        engine_->StreamWriteByte(addr, value);
    }

private:
    static constexpr uint32_t kBase         = 0x0A00B000u;
    static constexpr uint32_t kSize         = 0x4u;
    static constexpr uint32_t kLastByteLane = 0x1u;

    NecUpd89041NandEngine* engine_ = nullptr;
};

}

REGISTER_SERVICE(NecUpd89041NandStream);

}
