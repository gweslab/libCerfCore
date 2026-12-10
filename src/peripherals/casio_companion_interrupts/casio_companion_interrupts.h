#pragma once

#include "../casio_companion_block/casio_companion_block.h"

#include <atomic>
#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

class CasioCompanionInterrupts {
public:
    static constexpr uint32_t kSources        = 16u;
    static constexpr uint32_t kSourceCardSocket = 0u;
    static constexpr uint32_t kSourceKeys     = 1u;
    static constexpr uint32_t kSourcePins     = 2u;
    static constexpr uint32_t kSourceCommMode = 4u;
    static constexpr uint32_t kSourceUsb      = 7u;
    static constexpr uint32_t kSourceAudio    = 8u;
    static constexpr uint32_t kSourceTouch    = 9u;
    static constexpr uint32_t kBlockOffset    = 0x0004u;
    static constexpr uint32_t kBlockBytes  = 0x0010u + 4u * kSources - kBlockOffset;

    using Access = CasioCompanionAccess;

    static bool Owns(uint32_t companion_off);
    static bool SourceWord(uint32_t companion_off, uint32_t& index);

    void   PowerOn();
    Access Read(uint32_t companion_off, uint32_t raw_sources, uint32_t& out) const;
    Access Write(uint32_t companion_off, uint32_t value);

    uint32_t Summary(uint32_t raw_sources) const;
    bool     Line(uint32_t raw_sources) const;

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    std::atomic<uint32_t> words_[kSources] = {};
    std::atomic<uint32_t> output_enable_{0u};
};

}
