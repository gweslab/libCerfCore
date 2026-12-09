#pragma once

#include "small_page_nand_flash.h"

#include <array>
#include <bitset>
#include <cstdint>
#include <functional>
#include <map>
#include <utility>

namespace cerfcore {

class SmallPageNandOverlay final : public SmallPageNandStore {
public:
    explicit SmallPageNandOverlay(SmallPageNandStore& backing) : backing_(backing) {}

    void SetBuilder(std::function<void()> build) { build_ = std::move(build); }
    void Set(uint32_t page, const uint8_t* bytes);
    void ReadStoredPage(uint32_t page, uint8_t* dst) { backing_.ReadPage(page, dst); }

    void ReadPage   (uint32_t page,  uint8_t* dst)        override;
    void ProgramPage(uint32_t page,  const uint8_t* data) override;
    void EraseBlock (uint32_t block)                      override;

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;

private:
    struct Page {
        std::array<uint8_t, kPageBytes> bytes{};
        std::bitset<kPageBytes>         active;
    };

    void Build();

    SmallPageNandStore&      backing_;
    std::map<uint32_t, Page> pages_;
    std::function<void()>    build_;
};

}
