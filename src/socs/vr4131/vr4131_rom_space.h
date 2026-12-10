#pragma once

#include <cerfcore/core/service.h>

#include <atomic>
#include <cstdint>
#include <optional>

namespace cerfcore {

class Vr4131RomSpace : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override;
    void OnReady() override;

    void                    SetRomSize(uint16_t romsize) { romsize_.store(romsize, std::memory_order_release); }
    std::optional<uint32_t> ChipSelectAt(uint32_t pa) const;

private:
    static constexpr uint16_t kRomSizeReset = 0x1111u;

    std::atomic<uint16_t> romsize_{kRomSizeReset};
    bool                  dbus32_ = false;
};

}
