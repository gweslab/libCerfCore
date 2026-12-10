#pragma once

#include "../../storage/storage_image_file.h"
#include <cerfcore/core/service.h>

#include <cstddef>
#include <span>
#include <vector>

namespace cerfcore {

class DocG4NandStore final : public Service {
public:
    static constexpr size_t kBootBlockBytes = 0x800;

    explicit DocG4NandStore(CerfEmulator& emu);
    bool ShouldRegister() override;
    void OnReady() override;

    std::span<uint8_t> Nand();
    std::span<const uint8_t> BootBlock() const;
    void PersistNand(size_t offset, uint32_t length);

private:
    StorageImageFile file_;
    std::vector<uint8_t> image_;
};

}
