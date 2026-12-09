#include "scanned_guest_xip_image.h"

#include "rom_image_parse.h"
#include "rom_toc_lookup.h"
#include <cerfcore/core/board_database.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/log.h>

#include <utility>

namespace cerfcore {

namespace {

constexpr const char* kKernelModule = "nk.exe";

}

const ParsedTOCentry* ScannedGuestXipImage::FindModule(const char* name) {
    return found_ ? cerf::rom_toc::FindModule(xip_.toc, name) : nullptr;
}

bool ScannedGuestXipImage::KernelSubsystemVersion(uint16_t& major, uint16_t& minor) {
    const ParsedTOCentry* nk = FindModule(kKernelModule);
    return nk && cerf::rom_toc::ReadSubsystemVersion(ScannedBytes(), xip_, *nk, major, minor);
}

bool ScannedGuestXipImage::ScanForVictim(const char* image_name, uint32_t image_base_va) {
    const std::span<const uint8_t> bytes   = ScannedBytes();
    const auto                     victims = emu_.Get<BoardDatabase>().GaVideoDriverNames();
    for (const auto& ecec : cerf::rom_image_parse::FindAllEcec(bytes)) {
        ParsedXipRegion xip;
        if (!cerf::rom_image_parse::ParseXipAtEcec(bytes, ecec, image_base_va, xip)) continue;
        for (const auto& victim : victims) {
            if (!cerf::rom_toc::FindModule(xip.toc, victim)) continue;
            xip_   = std::move(xip);
            found_ = true;
            LOG(GuestAdditions, "%s XIP: ROMHDR 0x%08X physfirst=0x%08X physlast=0x%08X modules=%zu\n", image_name,
                xip_.toc.romhdr_va, xip_.toc.romhdr.physfirst, xip_.toc.romhdr.physlast, xip_.toc.modules.size());
            return true;
        }
    }
    LOG(GuestAdditions, "%s XIP: no XIP in the image holds a display-driver victim\n", image_name);
    return false;
}

}
