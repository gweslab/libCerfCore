#pragma once

#include <cstdint>
#include <span>

namespace cerfcore {

class StateReader;
class StateWriter;

class MarvellCf8381Boot {
public:
    void AcceptBlock(uint16_t declared_size, std::span<const uint8_t> bytes);
    uint16_t RequestedBytes() const;
    uint8_t Scratch() const;
    bool CommandReady() const;
    bool Running() const;
    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    enum class Phase : uint8_t { Rom, Header, Data, Running, Failed };
    Phase phase_ = Phase::Rom;
    uint16_t remaining_ = 0;
    bool received_helper_ = false;
    bool received_main_ = false;
};

}
