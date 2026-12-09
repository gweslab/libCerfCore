#pragma once

#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

class NecUpd89041NandEcc {
public:
    static constexpr uint32_t kCoveredBytes = 520u;
    static constexpr uint32_t kParityBytes  = 8u;
    static constexpr uint32_t kParityWords  = 6u;
    static constexpr uint16_t kWordMask     = 0x3FFu;

    static void Parity(const uint8_t* covered, uint8_t* parity);

    void Reset();
    void FeedByte(uint8_t value);
    void BeginStoredParity();
    void FeedStoredParity(uint16_t word);

    bool     StoredParityComplete() const { return stored_count_ == kParityWords; }
    uint32_t StoredParityCount() const { return stored_count_; }
    bool     Mismatch() const;
    uint16_t ResultHalf(uint32_t index) const;

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    uint16_t remainder_[kParityWords] = {};
    uint16_t stored_[kParityWords]    = {};
    uint32_t stored_count_            = 0;
};

}
