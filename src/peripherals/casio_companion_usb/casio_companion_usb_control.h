#pragma once

#include "../casio_companion_block/casio_companion_block.h"
#include "casio_companion_usb_function.h"

#include <cstdint>
#include <functional>

namespace cerfcore {

class EmulatedMemory;
class StateWriter;
class StateReader;

class CasioCompanionUsbControl : public CasioCompanionBlock<0x1300u, 0x320u> {
public:
    static constexpr uint32_t kOffConfigStat = 0x1450u;
    static constexpr uint32_t kOffEp2Count   = 0x14D8u;

    void   Init(EmulatedMemory& memory, std::function<void()> changed);
    void   SetPullUp(CasioCompanionUsbFunction::PullUpFn pull_up) { board_pull_up_ = std::move(pull_up); }
    void   PowerOn();
    Access Read(uint32_t companion_off, uint32_t& out);
    Access Write(uint32_t companion_off, uint32_t value);
    bool   IrqPending() const;

    CasioCompanionUsbFunction& Function() { return function_; }

    void SaveState(StateWriter& w);
    void RestoreState(StateReader& r);

private:
    static constexpr uint32_t kIntMasks = 3u;

    uint32_t Status() const;
    uint32_t CoreInterrupts() const;
    bool     ReadCore(uint32_t companion_off, uint32_t& out);
    bool     WriteCore(uint32_t companion_off, uint32_t value);
    bool     WriteDma(uint32_t companion_off, uint32_t value);
    bool     RunDma();

    CasioCompanionUsbFunction           function_;
    EmulatedMemory*                     memory_ = nullptr;
    CasioCompanionUsbFunction::PullUpFn board_pull_up_;
    uint32_t                            unit_enable_ = 0u;
    uint32_t                            reset_       = 0u;
    uint32_t                            core_enable_ = 0u;
    uint32_t                            dma_enable_  = 0u;
    uint32_t                            dma_dir_     = 0u;
    uint32_t                            dma_len_     = 0u;
    uint32_t                            dma_addr_    = 0u;
    uint32_t                            dma_done_    = 0u;
    uint32_t                            int_enable_  = 0u;
    uint32_t                            ep1_request_ = 0u;
    uint32_t                            int_mask_[kIntMasks]{};
};

}
