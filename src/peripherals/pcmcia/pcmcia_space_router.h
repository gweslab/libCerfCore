#pragma once

#include <cerfcore/peripherals/peripheral_base.h>
#include "../floating_bus.h"

namespace cerfcore {

class PcmciaSlot;

/* 16-bit PC Card static-window router. PA 0x20000000; socket = bit 28
   (256 MB each), region = bits 27:26 (64 MB: 0 I/O, 1 reserved, 2
   attribute, 3 common). See SA-1110 Fig 10-21, PXA255 Fig 6-26 and
   PXA27x Fig 6-6 in the respective developer manuals. */
class PcmciaSpaceRouter : public Peripheral {
public:
    using Peripheral::Peripheral;

    void OnReady() override;

    uint32_t MmioBase() const override { return 0x20000000u; }
    uint32_t MmioSize() const override { return 0x20000000u; }   /* 512 MB */

    uint8_t  ReadByte (uint32_t addr) override;
    uint16_t ReadHalf (uint32_t addr) override;
    void     WriteByte(uint32_t addr, uint8_t  value) override;
    void     WriteHalf(uint32_t addr, uint16_t value) override;

    /* Called from the board socket controller's OnReady. */
    void ProvideSockets(PcmciaSlot* socket0, PcmciaSlot* socket1);

    /* nullptr when no controller provided the socket. */
    PcmciaSlot* Socket(int n) const;

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override;

protected:
    enum class Region { Io, Reserved, Attribute, Common };

    static constexpr const char* kFloatingTag = "PC Card space";

    PcmciaSlot* Decode(uint32_t addr, Region* region,
                       uint32_t* card_offset) const;

    FloatingBus floating_;

private:
    PcmciaSlot* sockets_[2] = {};
};

}
