#include "casio_j740_spl_block_map.h"

#include "../../peripherals/nand/small_page_nand_flash.h"
#include "casio_j740_nand_tag.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace cerfcore {

namespace {

namespace nand_tag = cerf::casio_j740_nand_tag;

constexpr uint32_t kPagesPerBlock = SmallPageNandStore::kPagesPerBlock;
constexpr uint32_t kVotePages     = 5u;
constexpr uint32_t kVotesNeeded   = 3u;

}

CasioJ740SplBlockMap::CasioJ740SplBlockMap(uint32_t blocks, PageReader read)
    : blocks_(blocks), read_(std::move(read)), table_(blocks, kNoBlock) {
    ScanSpareArea();
}

CasioJ740SplBlockMap::Tag CasioJ740SplBlockMap::ReadTag(uint32_t page) {
    uint8_t bytes[SmallPageNandStore::kPageBytes];
    read_(page, bytes);
    Tag tag;
    tag.data = nand_tag::ReadAllocated(bytes, tag.logical);
    return tag;
}

void CasioJ740SplBlockMap::Claim(uint32_t logical, uint32_t physical) {
    if (logical < blocks_ && table_[logical] == kNoBlock) table_[logical] = uint16_t(physical);
}

void CasioJ740SplBlockMap::ScanSpareArea() {
    uint32_t votes[kVotePages];
    std::fill(std::begin(votes), std::end(votes), nand_tag::kNoLogical);
    for (uint32_t block = blocks_; block-- > nand_tag::kDataBlocks;) {
        uint32_t data = 0;
        for (uint32_t p = 0; p < kVotePages; ++p) {
            const Tag tag = ReadTag(block * kPagesPerBlock + p);
            if (!tag.data) continue;
            votes[p] = tag.logical;
            ++data;
        }
        if (data < kVotesNeeded) continue;
        for (uint32_t a = 0; a < kVotePages; ++a) {
            uint32_t same = 0;
            for (uint32_t b = 0; b < kVotePages; ++b) same += votes[b] == votes[a] ? 1u : 0u;
            if (same < kVotesNeeded) continue;
            Claim(votes[a], block);
            break;
        }
    }
}

uint32_t CasioJ740SplBlockMap::Physical(uint32_t logical_block, uint32_t page_in_block) {
    if (logical_block >= blocks_) return kNoBlock;
    if (table_[logical_block] != kNoBlock) return table_[logical_block];
    uint32_t start = 0;
    while (start < nand_tag::kDataBlocks && table_[start] != kNoBlock) ++start;
    for (uint32_t block = start; block < blocks_; ++block) {
        const Tag tag = ReadTag(block * kPagesPerBlock + page_in_block);
        if (!tag.data) continue;
        Claim(tag.logical, block);
        if (tag.logical == logical_block) break;
    }
    return table_[logical_block];
}

}
