#pragma once

#include <cerfcore/peripherals/peripheral_base.h>

#include "../casio_companion_interrupts/casio_companion_interrupts.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>

namespace cerfcore {

class NecUpd89041Interrupts : public Peripheral {
public:
    static constexpr uint32_t kSourceNandDmaOff = 12u;

    using Peripheral::Peripheral;

    bool ShouldRegister() override;
    void OnReady() override;

    uint32_t MmioBase() const override;
    uint32_t MmioSize() const override;

    uint32_t ReadWord(uint32_t addr) override;
    void     WriteWord(uint32_t addr, uint32_t value) override;
    uint16_t ReadHalf(uint32_t addr) override;
    void     WriteHalf(uint32_t addr, uint16_t value) override;

    template <class LevelFn>
    void PublishSource(uint32_t source, LevelFn&& level) {
        std::lock_guard<std::mutex> lk(cascade_mtx_);
        const uint32_t bit = 1u << source;
        if (level()) raw_sources_.fetch_or(bit, std::memory_order_acq_rel);
        else         raw_sources_.fetch_and(~bit, std::memory_order_acq_rel);
        DriveCascadeLocked();
    }

    void RegisterSourceWordWriteListener(uint32_t source, std::function<void()> fn);

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override { DriveCascade(); }

private:
    uint32_t Load(const char* op, uint32_t addr);
    void     Store(const char* op, uint32_t addr, uint32_t value);
    bool     OnSourceWord(uint32_t addr) const;
    void     DriveCascade();
    void     DriveCascadeLocked();

    CasioCompanionInterrupts interrupts_;
    std::atomic<uint32_t>    raw_sources_{0u};
    std::mutex               cascade_mtx_;
    std::function<void()>    word_written_[CasioCompanionInterrupts::kSources];
};

}
