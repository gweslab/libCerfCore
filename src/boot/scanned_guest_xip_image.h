#pragma once

#include "guest_xip_image.h"

#include <cstdint>
#include <span>

namespace cerfcore {

class ScannedGuestXipImage : public GuestXipImage {
public:
    using GuestXipImage::GuestXipImage;

    const ParsedXipRegion* Primary() override { return found_ ? &xip_ : nullptr; }
    const ParsedTOCentry*  FindModule(const char* name) override;
    bool KernelSubsystemVersion(uint16_t& major, uint16_t& minor) override;

protected:
    bool ScanForVictim(const char* image_name, uint32_t image_base_va);

    virtual std::span<const uint8_t> ScannedBytes() = 0;

private:
    ParsedXipRegion xip_;
    bool            found_ = false;
};

}
