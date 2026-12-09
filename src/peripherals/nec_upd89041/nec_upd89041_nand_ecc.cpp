#include "nec_upd89041_nand_ecc.h"

#include "../../core/bit_reverse.h"
#include <cerfcore/core/byte_order.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kWords        = NecUpd89041NandEcc::kParityWords;
constexpr uint32_t kSymbolBits   = 10u;
constexpr uint32_t kByteBits     = 8u;
constexpr uint32_t kByteShift    = kSymbolBits - kByteBits;
constexpr uint16_t kFieldTop     = 0x400u;
constexpr uint16_t kFieldModulus = 0x409u;
constexpr uint32_t kFieldOrder   = kFieldTop - 1u;

constexpr uint16_t MulAlpha(uint16_t a) {
    const auto shifted = static_cast<uint16_t>(a << 1);
    return (shifted & kFieldTop) ? static_cast<uint16_t>(shifted ^ kFieldModulus) : shifted;
}

struct LogTables {
    uint16_t power[kFieldOrder] = {};
    uint16_t log[kFieldTop]     = {};
};

constexpr LogTables BuildLogTables() {
    LogTables t;
    uint16_t  value = 1u;
    for (uint32_t i = 0; i < kFieldOrder; ++i) {
        t.power[i]    = value;
        t.log[value]  = static_cast<uint16_t>(i);
        value         = MulAlpha(value);
    }
    return t;
}

constexpr LogTables kLogTables = BuildLogTables();

constexpr uint16_t Product(uint16_t a, uint16_t b) {
    if (a == 0u || b == 0u) return 0u;
    const uint32_t sum = uint32_t{kLogTables.log[a]} + kLogTables.log[b];
    return kLogTables.power[sum >= kFieldOrder ? sum - kFieldOrder : sum];
}

struct Generator {
    uint16_t coefficient[kWords + 1] = {};
};

constexpr Generator BuildGenerator() {
    Generator g;
    g.coefficient[0] = 1u;
    uint16_t root    = 1u;
    for (uint32_t degree = 1; degree <= kWords; ++degree) {
        Generator next;
        for (uint32_t i = 0; i < degree; ++i) {
            next.coefficient[i]      = static_cast<uint16_t>(next.coefficient[i] ^ Product(g.coefficient[i], root));
            next.coefficient[i + 1u] = static_cast<uint16_t>(next.coefficient[i + 1u] ^ g.coefficient[i]);
        }
        g    = next;
        root = MulAlpha(root);
    }
    return g;
}

constexpr Generator kGenerator = BuildGenerator();

struct FeedbackRows {
    uint16_t word[kFieldTop][kWords] = {};
};

constexpr FeedbackRows BuildFeedbackRows() {
    FeedbackRows t;
    for (uint32_t feedback = 0; feedback < kFieldTop; ++feedback) {
        for (uint32_t k = 0; k < kWords; ++k)
            t.word[feedback][k] = Product(static_cast<uint16_t>(feedback), kGenerator.coefficient[kWords - 1u - k]);
    }
    return t;
}

constexpr FeedbackRows kFeedbackRows = BuildFeedbackRows();

struct ByteSymbols {
    uint16_t symbol[1u << kByteBits] = {};
};

constexpr ByteSymbols BuildByteSymbols() {
    ByteSymbols t;
    for (uint32_t value = 0; value < (1u << kByteBits); ++value)
        t.symbol[value] = static_cast<uint16_t>(ReverseBits(value, kByteBits) << kByteShift);
    return t;
}

constexpr ByteSymbols kByteSymbols = BuildByteSymbols();

uint16_t WordOf(uint16_t coefficient) {
    return static_cast<uint16_t>(ReverseBits(coefficient, kSymbolBits));
}

void Divide(uint16_t (&remainder)[kWords], uint8_t value) {
    const uint16_t(&row)[kWords] = kFeedbackRows.word[kByteSymbols.symbol[value] ^ remainder[0]];
    for (uint32_t k = 0; k + 1u < kWords; ++k) remainder[k] = static_cast<uint16_t>(remainder[k + 1u] ^ row[k]);
    remainder[kWords - 1u] = row[kWords - 1u];
}

void Pack(const uint16_t (&coefficient)[kWords], uint8_t* bytes) {
    const uint16_t v1 = WordOf(coefficient[0]);
    const uint16_t v2 = WordOf(coefficient[1]);
    const uint16_t v3 = WordOf(coefficient[2]);
    const uint16_t v4 = WordOf(coefficient[3]);
    const uint16_t v5 = WordOf(coefficient[4]);
    const uint16_t v6 = WordOf(coefficient[5]);
    bytes[0] = static_cast<uint8_t>(v6);
    bytes[1] = static_cast<uint8_t>(((v6 >> 8) & 0x3u) | ((v5 & 0x3Fu) << 2));
    bytes[2] = static_cast<uint8_t>(((v5 >> 6) & 0xFu) | ((v4 & 0xFu) << 4));
    bytes[3] = static_cast<uint8_t>(((v4 >> 4) & 0x3Fu) | ((v3 & 0x3u) << 6));
    bytes[4] = static_cast<uint8_t>(v3 >> 2);
    bytes[5] = static_cast<uint8_t>(v2);
    bytes[6] = static_cast<uint8_t>(((v2 >> 8) & 0x3u) | ((v1 & 0x3Fu) << 2));
    bytes[7] = static_cast<uint8_t>((v1 >> 6) & 0xFu);
}

}

void NecUpd89041NandEcc::Parity(const uint8_t* covered, uint8_t* parity) {
    uint16_t remainder[kWords] = {};
    for (uint32_t i = 0; i < kCoveredBytes; ++i) Divide(remainder, covered[i]);
    Pack(remainder, parity);
}

void NecUpd89041NandEcc::Reset() {
    for (uint32_t k = 0; k < kWords; ++k) {
        remainder_[k] = 0;
        stored_[k]    = 0;
    }
    stored_count_ = 0;
}

void NecUpd89041NandEcc::FeedByte(uint8_t value) {
    Divide(remainder_, value);
}

void NecUpd89041NandEcc::BeginStoredParity() {
    for (uint32_t k = 0; k < kWords; ++k) stored_[k] = 0;
    stored_count_ = 0;
}

void NecUpd89041NandEcc::FeedStoredParity(uint16_t word) {
    stored_[stored_count_++] = WordOf(word);
}

bool NecUpd89041NandEcc::Mismatch() const {
    for (uint32_t k = 0; k < kWords; ++k)
        if (remainder_[k] != stored_[k]) return true;
    return false;
}

uint16_t NecUpd89041NandEcc::ResultHalf(uint32_t index) const {
    uint16_t difference[kWords];
    for (uint32_t k = 0; k < kWords; ++k) difference[k] = static_cast<uint16_t>(remainder_[k] ^ stored_[k]);
    uint8_t bytes[kParityBytes];
    Pack(difference, bytes);
    return cerf::le::U16(bytes, 2u * index);
}

void NecUpd89041NandEcc::SaveState(StateWriter& w) const {
    w.Write("ecc_remainder", remainder_);
    w.Write("ecc_stored", stored_);
    w.Write("ecc_stored_count", stored_count_);
}

void NecUpd89041NandEcc::RestoreState(StateReader& r) {
    r.Read("ecc_remainder", remainder_);
    r.Read("ecc_stored", stored_);
    r.Read("ecc_stored_count", stored_count_);
}

}
