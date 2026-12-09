#pragma once

#include <cerfcore/peripherals/peripheral_base.h>

#include "../../core/board_parts.h"
#include "../peripheral_dispatcher.h"
#include "nec_upd89041_part_id.h"
#include "nec_upd89041_strap_board.h"
#include <cerfcore/core/cerf_emulator.h>

#include <cstdint>

namespace cerfcore {

namespace cerf_nec_upd89041_detail {

template <uint32_t kBase, uint32_t (NecUpd89041StrapBoard::*kRead)() const>
class NecUpd89041StrapWord : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override { return emu_.Get<BoardParts>().Has(PartId::NecUpd89041); }

    void OnReady() override {
        board_ = &emu_.Get<NecUpd89041StrapBoard>();
        emu_.Get<PeripheralDispatcher>().Register(this);
    }

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kStrapWordBytes; }

    uint32_t ReadWord(uint32_t) override { return (board_->*kRead)(); }

    uint16_t ReadHalf(uint32_t addr) override {
        return static_cast<uint16_t>((board_->*kRead)() >> ((addr - kBase) * 8u));
    }

private:
    static constexpr uint32_t kStrapWordBytes = 0x4u;

    const NecUpd89041StrapBoard* board_ = nullptr;
};

}

}
