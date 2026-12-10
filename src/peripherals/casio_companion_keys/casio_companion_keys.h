#pragma once

#include "../casio_companion_block/casio_companion_block.h"

#include <atomic>
#include <cstdint>
#include <functional>

namespace cerfcore {

class CasioKeyWord;
class StateWriter;
class StateReader;

class CasioCompanionKeys : public CasioCompanionBlock<0xA040u, 0x40u> {
public:
    void Init(CasioKeyWord& word, std::function<void()> on_status_change);
    void PowerOn();
    void ResetConfigBank();

    Access Read(uint32_t companion_off, uint32_t& out) const;
    Access Write(uint32_t companion_off, uint16_t value);

    void LatchWake(uint16_t bits);
    bool IrqPending() const;

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    uint16_t ArmedMask() const;

    const CasioKeyWord*   word_ = nullptr;
    std::function<void()> on_status_change_;

    std::atomic<uint16_t> enable_{0};
    std::atomic<uint16_t> latch_{0};
    std::atomic<uint16_t> cfg_[16] = {};
};

}
