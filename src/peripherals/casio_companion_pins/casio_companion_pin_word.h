#pragma once

#include <atomic>
#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

class CasioCompanionPinWord {
public:
    explicit CasioCompanionPinWord(bool level_high) : level_high_(level_high) {}

    void     PowerOn() { stored_.store(0u, std::memory_order_release); }
    uint32_t Read() const;
    bool     Write(uint32_t value);
    bool     Interrupt() const;
    void     SetLevel(bool high);
    void     RestoreLevel(bool high) { level_high_.store(high, std::memory_order_release); }
    bool     Level() const { return level_high_.load(std::memory_order_acquire); }

    void SaveState(StateWriter& w, const char* name) const;
    void RestoreState(StateReader& r, const char* name);

private:
    std::atomic<bool>     level_high_;
    std::atomic<uint32_t> stored_{0u};
};

}
