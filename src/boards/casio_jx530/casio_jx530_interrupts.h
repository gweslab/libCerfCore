#pragma once

#include <cerfcore/core/service.h>

#include <cstdint>

namespace cerfcore {

class StateReader;
class StateWriter;

class CasioJx530Interrupts : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override;
    void OnReady() override;

    static bool Owns(uint32_t off) { return off < kBlockBytes; }
    bool        ReadWord(uint32_t off, uint32_t& value) const;
    bool        Write(uint32_t off, uint32_t value);

    void SetAudioLines(bool switched, bool ended);

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);
    void PostRestore() { Drive(); }

private:
    static constexpr uint32_t kBlockBytes = 0x20u;

    uint16_t Status() const;
    void     Drive();
    void     Reset();

    uint16_t master_          = 0u;
    uint16_t enable_switched_ = 0u;
    uint16_t enable_ended_    = 0u;
    bool     switched_        = false;
    bool     ended_           = false;
};

}
