#include "../../boot/asus_galaxy_image.h"
#include "../../boot/boot_mode.h"
#include "../../boot/kernel_image_copier.h"
#include "../../boot/rom_wmstore_parse.h"
#include "../../peripherals/msystems_docg4/doc_g4_nand_store.h"
#include "asus_galaxy_family_id.h"
#include "asus_galaxy_system_volume.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/boot/guest_cold_boot.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/log.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/hibernation.h>

#include <algorithm>
#include <vector>

namespace cerfcore {
namespace {

namespace rom = cerf::rom_image_parse;

class AsusGalaxyNandBoot final : public BootMode {
public:
    using BootMode::BootMode;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    void OnReady() override {
        BootMode::OnReady();
        PlaceKernel(false);
        emu_.Get<Hibernation>().RegisterRomImage(kernel_bytes_);
        emu_.Get<GuestColdBoot>().RegisterReplay([this] { PlaceKernel(true); });
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) {
            if (!emu_.Get<GuestCpuReset>().DeliveredResetWasResume()) PlaceKernel(true);
        });
    }

    ColdEntry Entry() override { return {ColdEntry::Kind::kKernelVirtual, entry_va_}; }

private:
    void PlaceKernel(bool replay) {
        const auto nand = emu_.Get<DocG4NandStore>().Nand();
        std::vector<uint8_t> disk(asus_galaxy::kSystemBytes);
        for (size_t offset = 0; offset < disk.size(); offset += asus_galaxy::kSectorBytes) {
            const size_t lba = offset / asus_galaxy::kSectorBytes;
            const size_t physical = asus_galaxy::SystemPhysicalSector(lba) * DocG4NandRead::kSectorBytes;
            std::ranges::copy(nand.subspan(physical, asus_galaxy::kSectorBytes), disk.data() + offset);
        }
        std::vector<uint8_t> kernel;
        rom::WmstoreXip xip;
        if (!rom::DecodeAsusGalaxyStorageXip(disk, kernel) || !rom::WmstoreParseXip(kernel, xip)) {
            emu_.Get<Fatal>().UserError("ASUS P525: DiskOnChip has no usable OS partition");
        }
        if (replay && xip.entry_va != entry_va_) {
            emu_.Get<Fatal>().Die("DiskOnChip boot: the kernel entry moved from 0x%08X to 0x%08X",
                                 entry_va_, xip.entry_va);
        }
        emu_.Get<KernelImageCopier>().CopyToKernelVa(xip.base_va, kernel.data(), xip.flat_size,
                                                     replay, "DiskOnChip boot");
        entry_va_ = xip.entry_va;
        kernel_bytes_ = xip.flat_size;
        LOG(Boot, "DiskOnChip boot: XIP 0x%08X, %u bytes, entry 0x%08X\n",
            xip.base_va, xip.flat_size, entry_va_);
    }

    uint32_t entry_va_ = 0;
    uint32_t kernel_bytes_ = 0;
};

}

REGISTER_SERVICE_AS(AsusGalaxyNandBoot, BootMode);

}
