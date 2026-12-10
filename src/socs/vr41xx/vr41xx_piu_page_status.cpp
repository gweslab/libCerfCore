#include "vr41xx_piu_page_status.h"

#include "vr41xx_piu_regs.h"
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace cerf_vr41xx_piu_detail {

namespace {

constexpr uint16_t kPages = kPage0Intr | kPage1Intr;

uint16_t PageBit(uint16_t page) { return page == 0u ? kPage0Intr : kPage1Intr; }

}

bool Vr41xxPiuPageStatus::Full() const { return (Bits() & kPages) == kPages; }

void Vr41xxPiuPageStatus::Present(uint16_t page) { bits_.fetch_or(PageBit(page), std::memory_order_acq_rel); }

void Vr41xxPiuPageStatus::Lose(uint16_t page) {
    lost_page_ = page;
    bits_.fetch_or(kPadDlostIntr, std::memory_order_acq_rel);
}

uint16_t Vr41xxPiuPageStatus::Ack(uint16_t bits) {
    uint16_t invalid = bits & kPages;
    if ((bits & kPadDlostIntr) && lost_page_ != kNoPage) {
        invalid    = static_cast<uint16_t>(invalid | PageBit(lost_page_));
        lost_page_ = kNoPage;
    }
    bits_.fetch_and(static_cast<uint16_t>(~(invalid | (bits & kPadDlostIntr))), std::memory_order_acq_rel);
    return invalid;
}

uint16_t Vr41xxPiuPageStatus::OlderPageOvp(uint16_t next_page) const {
    const uint16_t pages = Bits() & kPages;
    uint16_t older = next_page;
    if (pages == kPage0Intr) older = 0u;
    if (pages == kPage1Intr) older = 1u;
    return older == 1u ? static_cast<uint16_t>(kOvp) : uint16_t{0};
}

void Vr41xxPiuPageStatus::Reset() {
    bits_.store(0u, std::memory_order_release);
    lost_page_ = kNoPage;
}

void Vr41xxPiuPageStatus::Save(StateWriter& w) const {
    w.Write("page_status", Bits());
    w.Write("lost_page", lost_page_);
}

void Vr41xxPiuPageStatus::Restore(StateReader& r) {
    uint16_t bits = 0;
    r.Read("page_status", bits);
    r.Read("lost_page", lost_page_);
    bits_.store(bits, std::memory_order_release);
}

}

}
