#pragma once

#include <cstdint>
#include <functional>
#include <vector>

namespace cerfcore {

class CasioJ740SplBlockMap {
public:
    static constexpr uint32_t kNoBlock = 0xFFFFu;

    using PageReader = std::function<void(uint32_t page, uint8_t* dst)>;

    CasioJ740SplBlockMap(uint32_t blocks, PageReader read);

    uint32_t Physical(uint32_t logical_block, uint32_t page_in_block);

private:
    struct Tag {
        bool     data    = false;
        uint32_t logical = 0;
    };

    Tag  ReadTag(uint32_t page);
    void ScanSpareArea();
    void Claim(uint32_t logical, uint32_t physical);

    uint32_t              blocks_;
    PageReader            read_;
    std::vector<uint16_t> table_;
};

}
