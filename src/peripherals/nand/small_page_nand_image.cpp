#include "small_page_nand_image.h"

#include <cstring>
#include <utility>

namespace cerfcore {

SmallPageNandImage::SmallPageNandImage(std::string name, uint32_t blocks, StorageImageFile::UserErrorFn user_error)
    : name_(std::move(name)), blocks_(blocks), storage_(std::move(user_error)) {}

void SmallPageNandImage::Open(const std::string& path) {
    const uint64_t expected = static_cast<uint64_t>(blocks_) * kBlockBytes;
    if (!storage_.Open(name_, path, expected)) return;
    for (uint32_t block = 0; block < blocks_; ++block) Fill(static_cast<uint64_t>(block) * kBlockBytes, kBlockBytes);
}

void SmallPageNandImage::Fill(uint64_t offset, uint32_t length) {
    uint8_t erased[kBlockBytes];
    std::memset(erased, kErased, length);
    storage_.WriteAt(offset, erased, length);
}

void SmallPageNandImage::ReadPage(uint32_t page, uint8_t* dst) {
    storage_.ReadAt(static_cast<uint64_t>(page) * kPageBytes, dst, kPageBytes);
}

void SmallPageNandImage::ProgramPage(uint32_t page, const uint8_t* data) {
    uint8_t cells[kPageBytes];
    ReadPage(page, cells);
    for (uint32_t i = 0; i < kPageBytes; ++i) cells[i] = static_cast<uint8_t>(cells[i] & data[i]);
    storage_.WriteAt(static_cast<uint64_t>(page) * kPageBytes, cells, kPageBytes);
}

void SmallPageNandImage::EraseBlock(uint32_t block) {
    Fill(static_cast<uint64_t>(block) * kBlockBytes, kBlockBytes);
}

}
