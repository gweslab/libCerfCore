#pragma once

#include <cerfcore/peripherals/peripheral_base.h>

#include "../../core/board_parts.h"
#include "../peripheral_dispatcher.h"
#include "nec_upd89041_card_socket.h"
#include "nec_upd89041_part_id.h"
#include <cerfcore/core/cerf_emulator.h>

#include <cstdint>

namespace cerfcore {

namespace cerf_nec_upd89041_detail {

template <uint32_t kBase, uint32_t kSize>
class NecUpd89041CardWindow : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override { return emu_.template Get<BoardParts>().Has(PartId::NecUpd89041); }

    void OnReady() override {
        socket_ = &emu_.template Get<NecUpd89041CardSocket>();
        emu_.template Get<PeripheralDispatcher>().Register(this);
    }

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kSize; }

    uint8_t  ReadByte (uint32_t addr) override { return socket_->ReadWindow8(addr); }
    uint16_t ReadHalf (uint32_t addr) override { return socket_->ReadWindow16(addr); }
    void     WriteByte(uint32_t addr, uint8_t value) override { socket_->WriteWindow8(addr, value); }
    void     WriteHalf(uint32_t addr, uint16_t value) override { socket_->WriteWindow16(addr, value); }

private:
    NecUpd89041CardSocket* socket_ = nullptr;
};

}

}
