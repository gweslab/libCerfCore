#pragma once

#include "small_page_nand_flash.h"

#include "../../storage/storage_image_file.h"

#include <cstdint>
#include <string>

namespace cerfcore {

class SmallPageNandImage final : public SmallPageNandStore {
public:
    SmallPageNandImage(std::string name, uint32_t blocks, StorageImageFile::UserErrorFn user_error);

    void Open(const std::string& path);

    void ReadPage   (uint32_t page,  uint8_t* dst)        override;
    void ProgramPage(uint32_t page,  const uint8_t* data) override;
    void EraseBlock (uint32_t block)                      override;

private:
    static constexpr uint32_t kBlockBytes = kPageBytes * kPagesPerBlock;

    void Fill(uint64_t offset, uint32_t length);

    std::string      name_;
    uint32_t         blocks_;
    StorageImageFile storage_;
};

}
