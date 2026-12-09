#include "vr4131_rom_space.h"

#include "../vr41xx/vr41xx_bcu_board.h"
#include "vr4131_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {

REGISTER_SERVICE(Vr4131RomSpace);

namespace {

constexpr uint64_t kRomSpaceBase  = 0x18000000u;
constexpr uint64_t kRomSpaceEnd   = 0x20000000u;
constexpr uint64_t kSizeCodeUnit  = 4u * 1024u * 1024u;
constexpr uint32_t kSizeFieldMask = 0x7u;
constexpr uint32_t kSizeShifts[4] = {12u, 8u, 4u, 0u};
constexpr uint32_t kBanks16Bit[4] = {3u, 2u, 1u, 0u};
constexpr uint32_t kBanks32Bit[4] = {1u, 0u, 3u, 2u};

}

bool Vr4131RomSpace::ShouldRegister() { return emu_.Get<BoardContext>().GetSocId() == SocId::Vr4131; }

void Vr4131RomSpace::OnReady() { dbus32_ = emu_.Get<Vr41xxBcuBoard>().Dbus32(); }

std::optional<uint32_t> Vr4131RomSpace::ChipSelectAt(uint32_t pa) const {
    if (pa < kRomSpaceBase || pa >= kRomSpaceEnd) return std::nullopt;
    const uint16_t  romsize = romsize_.load(std::memory_order_acquire);
    const uint32_t* banks   = dbus32_ ? kBanks32Bit : kBanks16Bit;
    uint64_t        top     = kRomSpaceEnd;
    for (uint32_t k = 0; k < 4u && top > kRomSpaceBase; ++k) {
        const uint32_t code  = (romsize >> kSizeShifts[k]) & kSizeFieldMask;
        const uint64_t bytes = kSizeCodeUnit << (code - 1u);
        if (pa + bytes >= top) return banks[k];
        top -= bytes;
    }
    return std::nullopt;
}

}
