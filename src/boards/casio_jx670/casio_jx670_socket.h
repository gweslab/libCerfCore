#pragma once

#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

class CasioJx670Socket {
public:
    void PowerOnRegisters();

    bool TryReadWord (uint32_t off, uint32_t& out) const;
    bool TryWriteWord(uint32_t off, uint32_t  value);

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    uint32_t socket_ctrl_ac8_ = 0;
    uint32_t socket_a038_     = 0;
};

}
