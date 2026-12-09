#include "casio_companion_interrupts.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kOffSummary      = CasioCompanionInterrupts::kBlockOffset;
constexpr uint32_t kOffOutputEnable = 0x0008u;
constexpr uint32_t kOffFirstWord    = 0x0010u;
constexpr uint32_t kBlockEnd        = CasioCompanionInterrupts::kBlockOffset + CasioCompanionInterrupts::kBlockBytes;

constexpr uint32_t kPowerOnWord3Index = (0x001Cu - kOffFirstWord) / 4u;
constexpr uint32_t kPowerOnWord3      = 0x30u;

constexpr uint32_t kOutputEnableBit = 0x1u;
constexpr uint32_t kWordWritable    = 0x3Fu;
constexpr uint32_t kWordEnable      = 0x8u;
constexpr uint32_t kWordLive        = 0xCu;

}

bool CasioCompanionInterrupts::Owns(uint32_t companion_off) {
    return companion_off >= kOffSummary && companion_off < kBlockEnd;
}

bool CasioCompanionInterrupts::SourceWord(uint32_t companion_off, uint32_t& index) {
    if (companion_off < kOffFirstWord || (companion_off & 3u) != 0u) return false;
    index = (companion_off - kOffFirstWord) / 4u;
    return true;
}

void CasioCompanionInterrupts::PowerOn() {
    for (std::atomic<uint32_t>& word : words_) word.store(0u, std::memory_order_release);
    words_[kPowerOnWord3Index].store(kPowerOnWord3, std::memory_order_release);
    output_enable_.store(0u, std::memory_order_release);
}

uint32_t CasioCompanionInterrupts::Summary(uint32_t raw_sources) const {
    uint32_t summary = 0u;
    for (uint32_t n = 0; n < kSources; ++n) {
        if (((raw_sources >> n) & 1u) != 0u && (words_[n].load(std::memory_order_acquire) & kWordEnable) != 0u)
            summary |= 1u << n;
    }
    return summary;
}

bool CasioCompanionInterrupts::Line(uint32_t raw_sources) const {
    if ((output_enable_.load(std::memory_order_acquire) & kOutputEnableBit) == 0u) return false;
    for (uint32_t n = 0; n < kSources; ++n) {
        if (((raw_sources >> n) & 1u) != 0u && (words_[n].load(std::memory_order_acquire) & kWordLive) == kWordLive)
            return true;
    }
    return false;
}

CasioCompanionInterrupts::Access CasioCompanionInterrupts::Read(uint32_t companion_off, uint32_t raw_sources,
                                                                uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (companion_off == kOffSummary) {
        out = Summary(raw_sources);
        return Access::kHandled;
    }
    if (companion_off == kOffOutputEnable) {
        out = output_enable_.load(std::memory_order_acquire);
        return Access::kHandled;
    }
    uint32_t index = 0u;
    if (!SourceWord(companion_off, index)) return Access::kRejected;
    out = words_[index].load(std::memory_order_acquire);
    return Access::kHandled;
}

CasioCompanionInterrupts::Access CasioCompanionInterrupts::Write(uint32_t companion_off, uint32_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (companion_off == kOffOutputEnable) {
        if ((value & ~kOutputEnableBit) != 0u) return Access::kRejected;
        output_enable_.store(value, std::memory_order_release);
        return Access::kHandled;
    }
    uint32_t index = 0u;
    if (!SourceWord(companion_off, index)) return Access::kRejected;
    words_[index].store(value & kWordWritable, std::memory_order_release);
    return Access::kHandled;
}

void CasioCompanionInterrupts::SaveState(StateWriter& w) const {
    for (const std::atomic<uint32_t>& word : words_) w.Write("girq_word", word.load(std::memory_order_acquire));
    w.Write("girq_output_enable", output_enable_.load(std::memory_order_acquire));
}

void CasioCompanionInterrupts::RestoreState(StateReader& r) {
    for (std::atomic<uint32_t>& word : words_) {
        uint32_t v = 0u;
        r.Read("girq_word", v);
        word.store(v, std::memory_order_release);
    }
    uint32_t enable = 0u;
    r.Read("girq_output_enable", enable);
    output_enable_.store(enable, std::memory_order_release);
}

}
