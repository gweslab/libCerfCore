#pragma once

#include "../casio_companion_block/casio_companion_block.h"

#include <cstdint>

namespace cerfcore {

class CerfEmulator;
class StateWriter;
class StateReader;

class CasioCompanionDrawEngine : public CasioCompanionBlock<0x0200u, 0x0040u> {
public:
    static constexpr uint32_t kStrideBytes = 512u;

    void Init(CerfEmulator& emu, uint8_t* vram, uint32_t vram_bytes);
    void PowerOn();

    Access Read(uint32_t companion_off, uint32_t& out) const;
    Access Write(uint32_t companion_off, uint32_t value);

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    void Run();
    void Fill(uint32_t dst);
    void Copy(uint32_t dst, uint32_t src);
    void ExpandMono(uint32_t dst, uint32_t src);
    void RequireSpan(uint32_t first, int64_t last, const char* what) const;
    uint16_t Pixel(uint32_t off) const;
    void     PutPixel(uint32_t off, uint16_t value);

    CerfEmulator* emu_        = nullptr;
    uint8_t*      vram_       = nullptr;
    uint32_t      vram_bytes_ = 0;

    uint32_t cmd_      = 0;
    uint32_t color_    = 0;
    uint32_t width_    = 0;
    uint32_t height_   = 0;
    uint32_t dst_lo_   = 0;
    uint32_t dst_hi_   = 0;
    uint32_t src_lo_   = 0;
    uint32_t src_hi_   = 0;
    uint32_t mono_lo_  = 0;
    uint32_t mono_hi_  = 0;
    uint32_t mono_bit_ = 0;
};

}
