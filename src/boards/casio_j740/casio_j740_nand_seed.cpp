#include "casio_j740_nand_seed.h"

#include "../../peripherals/nand/small_page_nand_flash.h"
#include "../../peripherals/samsung_k9f2808u0b/samsung_k9f2808u0b_geometry.h"
#include "casio_j740_family_id.h"
#include "casio_j740_nand_manifest.h"
#include "casio_j740_nand_tag.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/cerf_paths.h>
#include <cerfcore/core/device_config.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/host_file_bytes.h>
#include <cerfcore/core/log.h>
#include <cerfcore/platform/host_file.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace cerfcore {

REGISTER_SERVICE(CasioJ740NandSeed);

namespace {

namespace nand_tag = cerf::casio_j740_nand_tag;
namespace manifest = cerf::casio_j740_nand_manifest;

constexpr uint32_t kDataBytes     = 512u;
constexpr uint32_t kPageBytes     = SmallPageNandStore::kPageBytes;
constexpr uint32_t kPagesPerBlock = SmallPageNandStore::kPagesPerBlock;
constexpr uint32_t kBlocks        = kSamsungK9f2808u0bGeometry.blocks;
constexpr uint32_t kRestoreBlocks = nand_tag::kDataBlocks;
constexpr size_t   kBlockData     = size_t(kDataBytes) * kPagesPerBlock;
constexpr size_t   kRestoreBytes  = kBlockData * kRestoreBlocks;
constexpr size_t   kPaddedBytes   = kBlockData * kBlocks;
constexpr uint8_t  kErased        = SmallPageNandStore::kErased;

bool Erased(const uint8_t* data) {
    return std::all_of(data, data + kDataBytes, [](uint8_t b) { return b == kErased; });
}

}

bool CasioJ740NandSeed::ShouldRegister() {
    return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
}

void CasioJ740NandSeed::Seed(const std::string& store_path) {
    const DeviceConfig& cfg  = emu_.Get<DeviceConfig>();
    const std::string&  name = cfg.rom_be300_restore_image;
    std::vector<uint8_t> image;
    if (!TryReadHostFileBytes(ResolveDeviceFile(cfg.device_name, name), image))
        emu_.Get<Fatal>().UserError("NAND: rom.be300_restore_image %s cannot be read", name.c_str());
    const bool restore = image.size() == kRestoreBytes;
    const bool padded  = image.size() == kPaddedBytes;
    if (padded) {
        for (size_t at = kRestoreBytes; at < kPaddedBytes; ++at) {
            if (image[at] != kErased)
                emu_.Get<Fatal>().UserError("NAND: rom.be300_restore_image %s holds data past block %u at "
                                            "byte 0x%zX", name.c_str(), kRestoreBlocks - 1u, at);
        }
    }
    if (!restore && !padded)
        emu_.Get<Fatal>().UserError("NAND: rom.be300_restore_image %s holds %zu bytes; a restore image holds "
                                    "%zu or %zu", name.c_str(), image.size(), kRestoreBytes, kPaddedBytes);
    const bool physical        = manifest::Required(image);
    uint8_t*   manifest_sector = image.data() + kDataBytes;
    if (physical && Erased(manifest_sector)) {
        manifest::Write(manifest_sector, image);
        LOG(Boot, "NAND: the loader of rom.be300_restore_image %s checks a GZNAND1 manifest; wrote it to sector 1\n",
            name.c_str());
    }

    std::string nand(size_t(kPageBytes) * kPagesPerBlock * kBlocks, static_cast<char>(kErased));
    for (uint32_t b = 0; b < kBlocks; ++b) {
        for (uint32_t p = 0; p < kPagesPerBlock; ++p) {
            auto* page = reinterpret_cast<uint8_t*>(nand.data()) + (size_t(b) * kPagesPerBlock + p) * kPageBytes;
            if (b >= kRestoreBlocks) {
                nand_tag::Write(page, nand_tag::kFree, nand_tag::kNoLogical);
                continue;
            }
            std::memcpy(page, image.data() + b * kBlockData + size_t(p) * kDataBytes, kDataBytes);
            if (!physical || b < manifest::kBootBlocks) nand_tag::Write(page, nand_tag::kAllocated, b);
            else if (!Erased(page))                     nand_tag::WriteParity(page);
        }
    }
    uint32_t err = 0;
    if (!host_platform::ReplaceHostFileContents(store_path, nand, false, err, host_platform::TempNaming::kSingleWriter))
        emu_.Get<Fatal>().UserError("NAND: storage.nand %s cannot be written (error %u)", store_path.c_str(),
                                    err);
    LOG(Boot, "NAND: seeded storage.nand %s from rom.be300_restore_image %s\n", store_path.c_str(),
        name.c_str());
}

}
