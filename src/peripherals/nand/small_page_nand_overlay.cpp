#include "small_page_nand_overlay.h"

#include "../../storage/overlay_runs.h"

#include <cstring>
#include <vector>

namespace cerfcore {

namespace {

constexpr cerf::overlay_runs::Fields kRunFields{"nand_overlay_run_count", "nand_overlay_run_offset",
                                                "nand_overlay_run_length"};

}

void SmallPageNandOverlay::Build() {
    if (!build_) return;
    std::function<void()> build = std::move(build_);
    build_ = nullptr;
    build();
}

void SmallPageNandOverlay::Set(uint32_t page, const uint8_t* bytes) {
    Page& entry = pages_[page];
    std::memcpy(entry.bytes.data(), bytes, kPageBytes);
    entry.active.set();
}

void SmallPageNandOverlay::ReadPage(uint32_t page, uint8_t* dst) {
    Build();
    backing_.ReadPage(page, dst);
    const auto it = pages_.find(page);
    if (it == pages_.end()) return;
    for (uint32_t i = 0; i < kPageBytes; ++i)
        if (it->second.active[i]) dst[i] = it->second.bytes[i];
}

void SmallPageNandOverlay::ProgramPage(uint32_t page, const uint8_t* data) {
    Build();
    if (const auto it = pages_.find(page); it != pages_.end()) {
        for (uint32_t i = 0; i < kPageBytes; ++i)
            if (data[i] != kErased) it->second.active.reset(i);
    }
    backing_.ProgramPage(page, data);
}

void SmallPageNandOverlay::EraseBlock(uint32_t block) {
    Build();
    for (auto it = pages_.lower_bound(block * kPagesPerBlock);
         it != pages_.end() && it->first < (block + 1u) * kPagesPerBlock; ++it)
        it->second.active.reset();
    backing_.EraseBlock(block);
}

void SmallPageNandOverlay::SaveState(StateWriter& w) {
    Build();
    std::vector<uint32_t> active;
    for (const auto& [page, entry] : pages_)
        for (uint32_t i = 0; i < kPageBytes; ++i)
            if (entry.active[i]) active.push_back(page * kPageBytes + i);
    cerf::overlay_runs::Save(w, kRunFields, active);
}

void SmallPageNandOverlay::RestoreState(StateReader& r) {
    Build();
    const cerf::overlay_runs::Runs runs = cerf::overlay_runs::Load(r, kRunFields);
    size_t cursor = 0;
    for (auto& [page, entry] : pages_)
        for (uint32_t i = 0; i < kPageBytes; ++i)
            entry.active[i] = cerf::overlay_runs::Covers(runs, cursor, page * kPageBytes + i);
}

}
