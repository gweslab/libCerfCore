#include <cerfcore/peripherals/peripheral_base.h>

#include "../../peripherals/peripheral_dispatcher.h"
#include "../../socs/vr4131/vr4131_rom_space.h"
#include "casio_j740_boot_rom_area.h"
#include "casio_j740_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/cpu/emulated_memory.h>

#include <array>
#include <cstdint>

namespace cerfcore {

namespace {

constexpr uint32_t kRomSpaceBase = 0x18000000u;
constexpr uint32_t kRomSpaceEnd  = 0x20000000u;
constexpr uint32_t kRomAboveBoot = kCasioJ740BootRomPa + kCasioJ740BootRomBytes;

template <uint32_t kBase, uint32_t kEnd>
class CasioJ740BootRomMirror : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    void OnReady() override {
        rom_space_ = &emu_.Get<Vr4131RomSpace>();
        memory_    = &emu_.Get<EmulatedMemory>();
        emu_.Get<PeripheralDispatcher>().Register(this);
    }

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kEnd - kBase; }

    uint8_t  ReadByte(uint32_t addr) override { return Fetch(addr, 1u)[0]; }
    uint16_t ReadHalf(uint32_t addr) override { return cerf::le::U16(Fetch(addr, 2u).data()); }
    uint32_t ReadWord(uint32_t addr) override { return cerf::le::U32(Fetch(addr, 4u).data()); }

private:
    std::array<uint8_t, 4> Fetch(uint32_t addr, uint32_t bytes) {
        if (rom_space_->ChipSelectAt(addr) != rom_space_->ChipSelectAt(kCasioJ740BootRomPa))
            HaltUnsupportedAccess("ROM space read outside the boot ROM chip select", addr, 0);
        std::array<uint8_t, 4> out{};
        const uint32_t         pa = kCasioJ740BootRomPa + (addr & (kCasioJ740BootRomBytes - 1u));
        if (memory_->TryCopyOut(pa, out.data(), bytes) != bytes)
            HaltUnsupportedAccess("boot ROM mirror read is not backed", addr, 0);
        return out;
    }

    Vr4131RomSpace* rom_space_ = nullptr;
    EmulatedMemory* memory_    = nullptr;
};

using CasioJ740BootRomMirrorBelow = CasioJ740BootRomMirror<kRomSpaceBase, kCasioJ740BootRomPa>;
using CasioJ740BootRomMirrorAbove = CasioJ740BootRomMirror<kRomAboveBoot, kRomSpaceEnd>;

}

REGISTER_SERVICE(CasioJ740BootRomMirrorBelow);
REGISTER_SERVICE(CasioJ740BootRomMirrorAbove);

}
