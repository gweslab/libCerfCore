#pragma once

#include "../../execution/guest_cycle_clock.h"
#include "../../socs/cycle_anchored_counter.h"

#include <cstdint>
#include <functional>

namespace cerfcore {

class CerfEmulator;
class StateWriter;
class StateReader;

class CasioCompanionSampleClock {
public:
    using HaltFn = std::function<void(const char* reason)>;

    static bool CoversOneSet(uint32_t interval_units);

    void Init(CerfEmulator& emu, std::function<void()> on_sample, HaltFn halt);

    bool Running() const { return running_; }
    bool Overruns() const { return !CoversOneSet(units_); }
    void Start(uint32_t interval_units);
    void Rescale(uint32_t interval_units);
    void ArmNext();
    void Stop() { running_ = false; }

    void Save(StateWriter& w) const;
    void Restore(StateReader& r, uint32_t interval_units);
    void ArmRestored();

private:
    GuestCycleClock::Rate CyclesPerSample(uint32_t interval_units) const;
    void     Grid(uint64_t now);
    void     Arm();
    uint32_t SamplesToNext(uint64_t now) const;
    void     HaltRate(uint32_t interval_units) const;

    HaltFn                     halt_;
    GuestCycleClock*           clock_ = nullptr;
    GuestCycleClock::Event*    event_ = nullptr;
    NarrowCycleAnchoredCounter samples_;
    uint32_t                   next_    = 0;
    uint32_t                   units_   = 0;
    bool                       running_ = false;
};

}
