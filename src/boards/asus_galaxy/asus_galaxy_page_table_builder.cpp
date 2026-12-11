#include "../page_table_builder.h"

#include "asus_galaxy_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>

#include <cstdint>
#include <iterator>
#include <vector>

namespace cerfcore {

namespace {

constexpr DramRegion kDram = {0x88000000u, 0xA0000000u, 0x04000000u};
constexpr DramRegion kSramWindow = {0x9BA00000u, 0x5C000000u, 0x00100000u};
constexpr uint32_t kSramSize = 0x00040000u;
constexpr uint32_t kBootStackTopPa = 0xA0058000u;

constexpr DramRegion kOat[] = {
    {0x80000000u, 0x00000000u, 0x04000000u},
    {0x84000000u, 0x04000000u, 0x04000000u},
    kDram,
    {0x8F000000u, 0x40000000u, 0x02000000u},
    {0x91000000u, 0x2C000000u, 0x04000000u},
    {0x95000000u, 0x28000000u, 0x04000000u},
    {0x99000000u, 0x20000000u, 0x02000000u},
    {0x9B000000u, 0x4C000000u, 0x00100000u},
    {0x9B100000u, 0x48000000u, 0x00100000u},
    {0x9B200000u, 0x44000000u, 0x00100000u},
    {0x9B300000u, 0xE0000000u, 0x00100000u},
    {0x9B400000u, 0x14000000u, 0x00100000u},
    {0x9B500000u, 0x10000000u, 0x00100000u},
    {0x9B600000u, 0x0A000000u, 0x00100000u},
    {0x9B700000u, 0x08000000u, 0x00100000u},
    {0x9B800000u, 0x50000000u, 0x00100000u},
    {0x9B900000u, 0x58000000u, 0x00100000u},
    kSramWindow,
};

class AsusGalaxyPageTableBuilder : public PageTableBuilder {
public:
    using PageTableBuilder::PageTableBuilder;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    uint32_t InitStackTopPa() const override { return kBootStackTopPa; }

    uint32_t VaToPa(uint32_t va) const override {
        if (auto pa = FindMappedPhysicalAddress(kOat, va)) return *pa;
        emu_.Get<Fatal>().Die("AsusGalaxyPageTableBuilder: unmapped VA 0x%08X", va);
    }

    std::vector<DramRegion> CachedDramRegions() const override {
        return {kDram};
    }

    std::vector<BackedRegion> BackedMemoryRegions() const override {
        return {
            {kDram.va_base, kDram.pa_base, kDram.size, MemoryKind::kRam},
            {kSramWindow.va_base, kSramWindow.pa_base, kSramSize, MemoryKind::kRam},
        };
    }

    std::vector<DramRegion> MappedVaSpans() const override {
        return {std::begin(kOat), std::end(kOat)};
    }
};

}

REGISTER_SERVICE_AS(AsusGalaxyPageTableBuilder, PageTableBuilder);

}
