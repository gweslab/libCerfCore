#pragma once

#include <cerfcore/core/service.h>

#include <cstdint>
#include <vector>

namespace cerfcore {

class StateReader;
class StateWriter;

class CasioJx530Graphics : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override;
    void OnReady() override;

    static bool Owns(uint32_t off);
    bool        ReadWord(uint32_t off, uint32_t& value) const;
    bool        WriteWord(uint32_t off, uint32_t value);

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    uint8_t* Span(uint32_t offset, uint32_t bytes, const char* what);
    bool     MaskBit(uint32_t row, uint32_t column, uint32_t first_bit);
    bool     RunEngine();
    void     Copy(uint32_t rows, uint32_t width);
    void     Fill(uint32_t rows, uint32_t width, uint16_t color);
    void     MaskedFill(uint32_t rows, uint32_t width, uint32_t first_bit, uint16_t color);
    void     MaskedCopy(uint32_t rows, uint32_t width);
    bool     RunDma();
    void     Reset();

    std::vector<uint8_t> rect_;
    uint32_t             command_  = 0u;
    uint32_t             size_     = 0u;
    uint32_t             dst_      = 0u;
    uint32_t             src_      = 0u;
    uint32_t             staging_  = 0u;
    uint32_t             dma_mode_ = 0u;
    uint32_t             dma_last_ = 0u;
    uint32_t             dma_src_  = 0u;
    uint32_t             dma_dst_  = 0u;
};

}
