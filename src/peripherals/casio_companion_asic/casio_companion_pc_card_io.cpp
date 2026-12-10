#include <cerfcore/peripherals/peripheral_base.h>

#include "casio_companion_pc_card.h"

#include <cerfcore/core/cerf_emulator.h>
#include "../../boards/casio_jx530/casio_jx530_pcmcia_controller_part_id.h"
#include "../../boards/casio_tomcat/casio_tomcat_pcmcia_controller_part_id.h"
#include "../../core/board_parts.h"
#include "../peripheral_dispatcher.h"

#include <cstdint>

namespace cerfcore {

namespace {

constexpr uint32_t kIoBase = 0x1400C000u;
constexpr uint32_t kIoSize = 0x800u;

class CasioCompanionPcCardIo : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override {
        const BoardParts& parts = emu_.Get<BoardParts>();
        return parts.Has(PartId::CasioTomcatPcmciaController) || parts.Has(PartId::CasioJx530PcmciaController);
    }

    void OnReady() override { emu_.Get<PeripheralDispatcher>().Register(this); }

    uint32_t MmioBase() const override { return kIoBase; }
    uint32_t MmioSize() const override { return kIoSize; }

    uint8_t ReadByte(uint32_t addr) override { return emu_.Get<CasioCompanionPcCard>().ReadIo8(addr - kIoBase); }
    void WriteByte(uint32_t addr, uint8_t value) override {
        emu_.Get<CasioCompanionPcCard>().WriteIo8(addr - kIoBase, value);
    }
    uint16_t ReadHalf(uint32_t addr) override { return emu_.Get<CasioCompanionPcCard>().ReadIo16(addr - kIoBase); }
    void WriteHalf(uint32_t addr, uint16_t value) override {
        emu_.Get<CasioCompanionPcCard>().WriteIo16(addr - kIoBase, value);
    }
};

}

REGISTER_SERVICE(CasioCompanionPcCardIo);

}
