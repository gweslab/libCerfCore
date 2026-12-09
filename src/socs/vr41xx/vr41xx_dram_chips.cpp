#include "vr41xx_dram_chips.h"

#include "../../boards/page_table_builder.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include "vr41xx_bcu_board.h"

#include <cstdio>

namespace cerfcore {

REGISTER_SERVICE(Vr41xxDramChips);

namespace {

constexpr uint32_t kBanks = 4u;

}

bool Vr41xxDramChips::ShouldRegister() {
    return emu_.TryGet<Vr41xxBcuBoard>() != nullptr;
}

void Vr41xxDramChips::OnReady() {
    const auto wiring = emu_.Get<Vr41xxBcuBoard>().DramWiring();
    if (!wiring) return;

    const auto regions = emu_.Get<PageTableBuilder>().CachedDramRegions();
    size_t   k    = 0;
    uint32_t used = 0;
    for (uint32_t bank = 0; bank < kBanks; ++bank) {
        const uint32_t bytes = wiring->bank_chip_bytes[bank];
        if (bytes == 0u) continue;
        if (k >= regions.size() || regions[k].size - used < bytes) {
            emu_.Get<Fatal>().Die("Vr41xxDramChips: bank %u chip 0x%X has no matching "
                                  "cached DRAM region", bank, bytes);
        }
        chips_.push_back({ bank, regions[k].pa_base + used, bytes });
        used += bytes;
        if (used == regions[k].size) {
            ++k;
            used = 0u;
        }
    }
    if (k != regions.size() || used != 0u) {
        emu_.Get<Fatal>().Die("Vr41xxDramChips: %zu cached DRAM regions, %zu filled by "
                              "the populated banks", regions.size(), k);
    }
}

std::string Vr41xxDramChips::Mismatch(const BankDecode& decode) const {
    for (const Chip& chip : chips_) {
        if (!decode.checked(chip.bank)) continue;
        std::string why;
        uint32_t    base = 0u;
        for (uint32_t lower = 0u; lower < chip.bank; ++lower) {
            base += decode.span(lower, why);
            if (!why.empty()) return why;
        }
        const uint32_t span = decode.span(chip.bank, why);
        if (!why.empty()) return why;
        const bool covers = decode.span_mirrors_chip ? span >= chip.bytes : span == chip.bytes;
        if (base != chip.base || !covers) {
            char buf[128];
            std::snprintf(buf, sizeof(buf), "bank %u decodes 0x%08X..0x%08X, not its 0x%X chip at 0x%08X",
                          chip.bank, base, base + span, chip.bytes, chip.base);
            return buf;
        }
    }
    return {};
}

}
