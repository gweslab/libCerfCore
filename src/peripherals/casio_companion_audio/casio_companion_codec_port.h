#pragma once

#include <cstdint>
#include <functional>

namespace cerfcore {

class CerfEmulator;
class StateWriter;
class StateReader;

class CasioCompanionCodecPort {
public:
    void Init(CerfEmulator& emu, std::function<void(bool)> on_rate_doubler);
    void PowerOnRegisters();

    bool TryReadWord(uint32_t off, uint32_t& out) const;
    bool TryWriteWord(uint32_t off, uint32_t value);

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    void WriteCommand(uint32_t value);

    CerfEmulator*             emu_ = nullptr;
    std::function<void(bool)> on_rate_doubler_;
    uint16_t regs_[6] = {};
    uint8_t  written_ = 0;
    uint32_t data_    = 0;
};

}
