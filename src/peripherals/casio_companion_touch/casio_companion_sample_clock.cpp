#include "casio_companion_sample_clock.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/state/state_stream.h>

#include <cstdio>

namespace cerfcore {

namespace {

constexpr uint64_t kIntervalUnitNum = 1u;
constexpr uint64_t kIntervalUnitDen = 75000u;
constexpr int64_t  kSetConversionNs = 4 * 10000;

}

bool CasioCompanionSampleClock::CoversOneSet(uint32_t interval_units) {
    return uint64_t{interval_units} * kIntervalUnitNum * 1000000000u >=
           static_cast<uint64_t>(kSetConversionNs) * kIntervalUnitDen;
}

void CasioCompanionSampleClock::Init(CerfEmulator& emu, std::function<void()> on_sample, HaltFn halt) {
    halt_  = std::move(halt);
    clock_ = &emu.Get<GuestCycleClock>();
    event_ = clock_->Add(std::move(on_sample));
}

void CasioCompanionSampleClock::Start(uint32_t interval_units) {
    units_   = interval_units;
    running_ = true;
    if (units_ != 0u) Grid(clock_->Cycles());
    Arm();
}

void CasioCompanionSampleClock::Rescale(uint32_t interval_units) {
    const bool gridded = units_ != 0u;
    units_ = interval_units;
    if (units_ != 0u) {
        const uint64_t now = clock_->Cycles();
        if (!gridded) {
            Grid(now);
        } else {
            const GuestCycleClock::Rate cycles = CyclesPerSample(units_);
            if (!samples_.Rescale(now, cycles.num, cycles.den)) HaltRate(units_);
        }
    }
    Arm();
}

void CasioCompanionSampleClock::Grid(uint64_t now) {
    const GuestCycleClock::Rate cycles = CyclesPerSample(units_);
    if (!samples_.SetRatio(cycles.num, cycles.den)) HaltRate(units_);
    samples_.Anchor(now, 0u);
    next_ = 0u;
}

void CasioCompanionSampleClock::ArmNext() {
    next_ = samples_.CountAt(clock_->Cycles()) + 1u;
    Arm();
}

GuestCycleClock::Rate CasioCompanionSampleClock::CyclesPerSample(uint32_t interval_units) const {
    const GuestCycleClock::Rate rate = clock_->ClockRate();
    const uint64_t mul = uint64_t{interval_units} * kIntervalUnitNum;
    if (!rate.ScaleFits(mul, kIntervalUnitDen)) HaltRate(interval_units);
    return rate.Scaled(mul, kIntervalUnitDen);
}

void CasioCompanionSampleClock::Arm() {
    if (units_ == 0u) {
        clock_->Arm(event_, clock_->Cycles());
        return;
    }
    const uint32_t ticks = next_ - samples_.AnchorCount();
    if (Overruns()) {
        clock_->Arm(event_, samples_.CycleOfTick(ticks + 1u));
        return;
    }
    clock_->Arm(event_, samples_.CycleOfTick(ticks) + clock_->NsToCycles(kSetConversionNs));
}

uint32_t CasioCompanionSampleClock::SamplesToNext(uint64_t now) const {
    const int32_t ahead = static_cast<int32_t>(next_ - samples_.CountAt(now));
    return ahead > 0 ? static_cast<uint32_t>(ahead) : 0u;
}

void CasioCompanionSampleClock::HaltRate(uint32_t interval_units) const {
    const GuestCycleClock::Rate rate = clock_->ClockRate();
    char reason[128];
    std::snprintf(reason, sizeof(reason), "a sample interval of %u units against the %llu/%llu Hz core does not fit",
                  static_cast<unsigned>(interval_units), static_cast<unsigned long long>(rate.num),
                  static_cast<unsigned long long>(rate.den));
    halt_(reason);
}

void CasioCompanionSampleClock::Save(StateWriter& w) const {
    const uint64_t now     = clock_->Cycles();
    const bool     gridded = running_ && units_ != 0u;
    w.Write<uint8_t>("sampling", running_ ? 1u : 0u);
    w.Write<uint32_t>("samples_to_next", gridded ? SamplesToNext(now) : 0u);
    w.Write<uint64_t>("sample_phase", gridded ? samples_.PhaseAt(now) : 0u);
    w.Write<uint64_t>("sample_phase_den", gridded ? samples_.PhaseDenominator() : 1u);
}

void CasioCompanionSampleClock::Restore(StateReader& r, uint32_t interval_units) {
    uint8_t  running  = 0;
    uint32_t to_next  = 0;
    uint64_t phase    = 0;
    uint64_t phase_den = 1;
    r.Read("sampling", running);
    r.Read("samples_to_next", to_next);
    r.Read("sample_phase", phase);
    r.Read("sample_phase_den", phase_den);
    clock_->Disarm(event_);
    units_   = interval_units;
    running_ = running != 0u;
    if (!running_ || units_ == 0u) return;
    const GuestCycleClock::Rate cycles = CyclesPerSample(units_);
    if (!samples_.SetRatio(cycles.num, cycles.den)) HaltRate(units_);
    samples_.AnchorAtPhase(clock_->Cycles(), 0u, phase, phase_den);
    next_ = to_next;
}

void CasioCompanionSampleClock::ArmRestored() {
    if (running_) Arm();
}

}
