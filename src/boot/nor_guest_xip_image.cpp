#include "scanned_guest_xip_image.h"

#include "../storage/nor_flash_store.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/device_config.h>

namespace cerfcore {

namespace {

class NorGuestXipImage final : public ScannedGuestXipImage {
public:
    using ScannedGuestXipImage::ScannedGuestXipImage;

    bool ShouldRegister() override {
        return emu_.Get<DeviceConfig>().guest_additions && emu_.TryGet<NorFlashStore>() != nullptr;
    }

    void OnReady() override { ScanForVictim("NOR", 0u); }

    void Patch(uint32_t pa, std::span<const uint8_t> bytes) override {
        if (InArray(pa, uint32_t(bytes.size()))) {
            auto& store = emu_.Get<NorFlashStore>();
            store.Overlay(pa - store.PaBase(), bytes.data(), uint32_t(bytes.size()));
            return;
        }
        PatchRam(pa, bytes);
    }

protected:
    std::span<const uint8_t> ScannedBytes() override { return emu_.Get<NorFlashStore>().Array(); }

private:
    bool InArray(uint32_t pa, uint32_t length) {
        auto&          store = emu_.Get<NorFlashStore>();
        const uint64_t end   = uint64_t(store.PaBase()) + store.Array().size();
        return pa >= store.PaBase() && uint64_t(pa) + length <= end;
    }
};

}

REGISTER_SERVICE_AS(NorGuestXipImage, GuestXipImage);

}
