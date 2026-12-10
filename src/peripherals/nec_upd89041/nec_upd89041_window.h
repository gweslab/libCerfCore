#pragma once

#include "../../core/board_parts.h"
#include "../../socs/reg_window_impl.h"
#include "nec_upd89041_part_id.h"
#include <cerfcore/core/cerf_emulator.h>

#include <cstdint>

namespace cerfcore {

namespace cerf_nec_upd89041_detail {

using cerf_reg_window_detail::OtherReset;
using cerf_reg_window_detail::ReadKind;
using cerf_reg_window_detail::RegSpec;
using cerf_reg_window_detail::RegWindowModel;
using cerf_reg_window_detail::WriteKind;

constexpr RegSpec kWordHigh{ReadKind::kZero, WriteKind::kDrop, 0x0000u, 0x0000u, 0xFFFFu, OtherReset::kRetain};

constexpr RegWindowModel WordWindow(uint32_t base, uint32_t size) {
    RegWindowModel m{base, size, size / 2u, true, {}};
    m.word_slots = true;
    return m;
}

constexpr void SetWord(RegWindowModel& m, uint32_t off, ReadKind read, WriteKind write, uint16_t reset = 0u) {
    const uint16_t wmask = write == WriteKind::kStored ? uint16_t{0xFFFFu} : uint16_t{0x0000u};
    m.reg[off / 2u]      = RegSpec{read, write, wmask, reset, 0x0000u, OtherReset::kRetain};
    m.reg[off / 2u + 1u] = kWordHigh;
}

constexpr void SetAcceptedWord(RegWindowModel& m, uint32_t off, ReadKind read, uint16_t accepted,
                               uint16_t reset = 0u) {
    m.reg[off / 2u] = RegSpec{read, WriteKind::kDrop, 0x0000u, reset, static_cast<uint16_t>(~accepted),
                              OtherReset::kRetain};
    m.reg[off / 2u + 1u] = kWordHigh;
}

struct GuardedWordSpec {
    uint16_t inputs      = 0x0000u;
    uint16_t power_on    = 0x0000u;
    uint16_t settable    = 0x0000u;
    uint16_t clearable   = 0x0000u;
    uint16_t idle_clears = 0x0000u;
};

constexpr void SetGuardedWord(RegWindowModel& m, uint32_t off, GuardedWordSpec s) {
    m.reg[off / 2u] = RegSpec{ReadKind::kStored,
                              WriteKind::kStored,
                              static_cast<uint16_t>(s.settable | s.clearable),
                              static_cast<uint16_t>(s.inputs | s.power_on),
                              static_cast<uint16_t>(~(s.settable | s.inputs | s.idle_clears)),
                              OtherReset::kRetain};
    m.reg[off / 2u + 1u] = kWordHigh;
}

template <const RegWindowModel& M>
class NecUpd89041Window : public cerf_reg_window_detail::RegWindow<M> {
public:
    using cerf_reg_window_detail::RegWindow<M>::RegWindow;

    bool ShouldRegister() override { return this->emu_.template Get<BoardParts>().Has(PartId::NecUpd89041); }
};

}

}
