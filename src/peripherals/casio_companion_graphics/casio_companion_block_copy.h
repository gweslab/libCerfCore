#pragma once

#include "../casio_companion_block/casio_companion_block.h"

#include <cstdint>

namespace cerfcore {

class CerfEmulator;
class StateWriter;
class StateReader;

class CasioCompanionBlockCopy : public CasioCompanionBlock<0x0A00u, 0x0020u> {
public:
    void Init(CerfEmulator& emu, uint8_t* vram, uint32_t vram_bytes);
    void PowerOn();

    Access Read(uint32_t companion_off, uint32_t& out) const;
    Access Write(uint32_t companion_off, uint32_t value);

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    void Run();

    CerfEmulator* emu_        = nullptr;
    uint8_t*      vram_       = nullptr;
    uint32_t      vram_bytes_ = 0;

    uint32_t op_        = 0;
    uint32_t len_words_ = 0;
    uint32_t src_       = 0;
    uint32_t dst_       = 0;
};

}
