#include "asus_galaxy_family_id.h"
#include "asus_galaxy_system_volume.h"
#include "../../boot/asus_galaxy_image.h"
#include "../../peripherals/msystems_docg4/doc_g4_nand_factory.h"
#include "../../peripherals/msystems_docg4/doc_g4_nand_read.h"
#include "../../peripherals/msystems_docg4/doc_g4_nand_store.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/cerf_paths.h>
#include <cerfcore/core/device_config.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/host_file_bytes.h>

#include <cerfcore/core/byte_order.h>

#include <algorithm>
#include <array>
#include <string_view>

namespace cerfcore {

namespace {

using cerf::le::Put16;
using cerf::le::Put32;
using cerf::le::U32;
constexpr size_t kSectorDataBytes = 512;
constexpr size_t kSpareCheckedBytes = 8;
constexpr size_t kRecordBytes = DocG4NandRead::kSectorBytes;
using asus_galaxy::kSectorsPerBlock;
using asus_galaxy::kReliableSectorsPerBlock;
using asus_galaxy::kReliableBlocks;
constexpr size_t kWritableStartBlock = 0xBA;
constexpr uint32_t kUserVolumeBytes = 0x04B00000;
constexpr uint32_t kCalibrationVolumeBytes = 0x00300000;

std::span<uint8_t, kRecordBytes> Record(std::vector<uint8_t>& image, size_t physical_sector) {
    return std::span<uint8_t, kRecordBytes>(image.data() + DocG4NandStore::kBootBlockBytes + physical_sector * kRecordBytes, kRecordBytes);
}

void SetEcc(std::span<uint8_t, kRecordBytes> sector) {
    constexpr size_t kBchOffset = kSectorDataBytes + kSpareCheckedBytes;
    sector[kBchOffset - 1] = ComputeDocG4HammingParity(sector.subspan<kSectorDataBytes, 7>());
    const auto parity = ComputeDocG4BchParity(sector.first<kBchOffset>());
    std::ranges::copy(parity, sector.begin() + kBchOffset);
}

void SetSectorLink(std::span<uint8_t, kRecordBytes> sector, uint16_t unit, uint16_t slot, bool reliable) {
    Put16(sector.data() + kSectorDataBytes, static_cast<uint16_t>(0xB800u | slot));
    Put16(sector.data() + kSectorDataBytes + 2, slot == 0 ? unit : static_cast<uint16_t>(0xC000u | (slot - 1u)));
    if (slot == 0) {
        sector[kSectorDataBytes + 6] = 0x70;
        if (!reliable) sector.back() = 0;
    }
    SetEcc(sector);
}

void BuildChipInfo(std::vector<uint8_t>& image) {
    // An all-good block bitmap and two copies of the programmed factory marker.
    auto chip_info = Record(image, 0);
    const auto parity = ComputeDocG4BchParity(chip_info.first<DocG4NandRead::kChipInfoBytes>());
    std::ranges::copy(parity, chip_info.begin() + DocG4NandRead::kChipInfoBytes);
    for (size_t physical : {16u, 24u}) {
        auto marker = Record(image, physical);
        marker.back() = 0;
        SetEcc(marker);
    }
}

void BuildMediaHeader(std::vector<uint8_t>& image) {
    // The two CNAND descriptors are the on-media geometry emitted by Galaxy EBOOT
    // for the supported CAP layout. The checkpoint area is initially erased.
    constexpr std::array<uint32_t, 14> system_geometry = {
        0xB1, 0xA6, 7, 3, 1, 7, 0xB6, 6, 0x14700001, 0, 4, 1, 0, 0,
    };
    constexpr std::array<uint32_t, 12> user_geometry = {
        0x149, 0x136, 0xE, 3, 2, 0xB9, 0x1FF, 0xB7, 0x1C700000, 0xFF, 8, 1,
    };
    auto header = Record(image, 0xA00);
    std::ranges::fill(header, uint8_t{0});
    std::ranges::copy(std::string_view("CNAND"), header.begin());
    Put32(header.data() + 0x10, 2);
    std::ranges::copy(std::string_view("6320_"), header.begin() + 0x1C);
    Put32(header.data() + 0x24, 1);
    std::ranges::copy(std::string_view("6100CORE0000"), header.begin() + 0x2C);
    for (size_t i = 0; i < system_geometry.size(); ++i)
        Put32(header.data() + 0x3C + i * 4, system_geometry[i]);
    for (size_t i = 0; i < user_geometry.size(); ++i)
        Put32(header.data() + 0x74 + i * 4, user_geometry[i]);
    SetEcc(header);
    std::ranges::copy(header, Record(image, 0xA08).begin());
}

void BuildWritablePartition(std::vector<uint8_t>& image) {
    // Predeclare the partition at the OEM formatter's LBA, then let Windows
    // create the FAT volume. MSPART keeps using the starting LBA it first read.
    constexpr std::array<uint8_t, 8> kPartitionHeader = {
        0x80, 1, 1, 0, 0x06, 0, 0xCA, 0xD2,
    };
    auto mbr = Record(image, kWritableStartBlock * kSectorsPerBlock);
    std::ranges::fill(mbr.first<kSectorDataBytes>(), uint8_t{0});
    mbr[0] = 0xE9;
    mbr[1] = 0xFD;
    mbr[2] = 0xFF;
    std::ranges::copy(kPartitionHeader, mbr.begin() + 0x1BE);
    Put32(mbr.data() + 0x1C6, 0x0A);
    Put32(mbr.data() + 0x1CA, 0x26340);
    Put16(mbr.data() + 0x1FE, 0xAA55);
    SetSectorLink(mbr, 0, 0, true);
}

bool SeedAsusGalaxyNand(std::span<const uint8_t> disk, std::vector<uint8_t>& image) {
    constexpr size_t kCapFormatOffset = 0x1404;
    if (disk.size() != asus_galaxy::kSystemBytes || U32(disk.data(), kCapFormatOffset) != 3
        || U32(disk.data(), kCapFormatOffset + 4) != 2
        || U32(disk.data(), kCapFormatOffset + 8) != asus_galaxy::kSystemBytes
        || U32(disk.data(), kCapFormatOffset + 12) != kUserVolumeBytes
        || U32(disk.data(), kCapFormatOffset + 16) != kCalibrationVolumeBytes) {
        return false;
    }

    image.assign(DocG4NandStore::kBootBlockBytes + DocG4NandRead::kRawImageBytes, 0xFF);
    BuildChipInfo(image);
    BuildMediaHeader(image);

    constexpr size_t kReliableAreaSectors = kReliableBlocks * kReliableSectorsPerBlock;
    for (size_t lba = 0; lba < disk.size() / kSectorDataBytes; ++lba) {
        const bool reliable = lba < kReliableAreaSectors;
        const size_t area_lba = reliable ? lba : lba - kReliableAreaSectors;
        const size_t slots_per_unit = reliable ? kReliableSectorsPerBlock : kSectorsPerBlock;
        const size_t physical = asus_galaxy::SystemPhysicalSector(lba);
        const size_t unit = area_lba / slots_per_unit + (reliable ? 0 : kReliableBlocks);
        auto sector = Record(image, physical);
        std::ranges::copy(disk.subspan(lba * kSectorDataBytes, kSectorDataBytes), sector.begin());
        SetSectorLink(sector, static_cast<uint16_t>(unit), static_cast<uint16_t>(area_lba % slots_per_unit), reliable);
    }
    BuildWritablePartition(image);
    return true;
}

class AsusGalaxyNandFactory : public DocG4NandFactory {
public:
    using DocG4NandFactory::DocG4NandFactory;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    bool BuildImage(std::vector<uint8_t>& image) const override {
        const auto& cfg = emu_.Get<DeviceConfig>();
        std::vector<uint8_t> cap;
        if (cfg.rom_primary.empty() ||
            !TryReadHostFileBytes(ResolveDeviceFile(cfg.device_name, cfg.rom_primary), cap)) return false;

        cerf::rom_image_parse::AsusGalaxyImage package;
        std::string error;
        if (!cerf::rom_image_parse::DecodeAsusGalaxyCap(cap, package, error)) {
            emu_.Get<Fatal>().UserError("%s", error.c_str());
        }
        if (package.ipl.size() != DocG4NandStore::kBootBlockBytes ||
            !SeedAsusGalaxyNand(package.storage, image)) return false;
        std::ranges::copy(package.ipl, image.begin());
        return true;
    }
};

}  // namespace

REGISTER_SERVICE_AS(AsusGalaxyNandFactory, DocG4NandFactory);

}
