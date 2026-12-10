#pragma once

#include "../../peripherals/touch/host_pen_input.h"
#include "../../socs/vr41xx/vr41xx_piu_page_status.h"
#include "../../socs/vr41xx/vr41xx_piu_pen_contact.h"
#include "casio_companion_sample_clock.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>

namespace cerfcore {

class CerfEmulator;
class StateWriter;
class StateReader;

class CasioCompanionTouch {
public:
    using HaltFn = std::function<void(const char* reason)>;

    struct PanelPoint {
        int x = 0;
        int y = 0;
    };
    using PanelFn = std::function<PanelPoint(int panel_x, int panel_y)>;
    using PortFn  = std::function<uint16_t(uint32_t command)>;

    void Init(CerfEmulator& emu, std::function<void()> on_status_change, HaltFn halt, PanelFn panel,
              PortFn port);
    void PowerOnRegisters();

    bool TryReadHalf (uint32_t off, uint16_t& out);
    bool TryWriteHalf(uint32_t off, uint16_t  value);
    bool TryReadWord (uint32_t off, uint32_t& out);
    bool TryWriteWord(uint32_t off, uint32_t  value);

    void SetPen(bool down, int surface_x, int surface_y);
    void OnCaptureLost();
    void PressPanelZone(uint16_t panel_x, uint16_t panel_y);
    void ReleasePanelZone();

    bool IrqPending() const;

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);
    void PostRestore();

private:
    void OnSampleEvent();
    void OnRateChange();
    void ApplyPenLocked(bool down, int surface_x, int surface_y);
    uint32_t SampleIntervalLocked() const;
    void HaltRegisterValue(const char* format, uint32_t value) const;
    bool SamplingLocked() const;
    void PresentSampleLocked();
    void DataLostLocked(uint16_t lost_page);
    void InvalidatePagesLocked(uint16_t pages);
    void WriteControlLocked(uint32_t value);
    void HaltProhibitedWrite(uint16_t old_cfg, uint16_t new_cfg) const;
    void ResetPiuLocked();
    bool StartTouchScanLocked();
    void StartPenScanLocked();
    void CommandScanLocked();
    void NotifyStatus();
    uint32_t Status() const;
    void     ClearStatus(uint32_t bits);

    CerfEmulator* emu_ = nullptr;
    HaltFn        halt_;
    PanelFn       panel_;
    PortFn        port_;

    mutable std::mutex mtx_;

    uint16_t ctrl_300_ = 0;
    uint16_t state_ = 0;
    uint32_t param_308_ = 0;
    uint32_t param_30C_ = 0;
    uint32_t param_310_ = 0;
    uint32_t command_314_ = 0;
    uint32_t param_318_ = 0;
    uint16_t command_data_390_ = 0;
    uint32_t cfg_3C8_ = 0;
    uint16_t adc0_[4] = {};
    uint16_t adc1_[4] = {};
    uint16_t next_page_ = 0;

    uint16_t raw_x_ = 0;
    uint16_t raw_y_ = 0;
    bool     pen_down_ = false;
    Vr41xxPiuPenContact contact_{true};

    cerf_vr41xx_piu_detail::Vr41xxPiuPageStatus pages_;
    std::atomic<bool> pen_event_{false};
    std::atomic<bool> command_pending_{false};
    std::atomic<uint32_t> int_enable_{0};
    std::function<void()> on_status_change_;

    CasioCompanionSampleClock samples_;
    HostPenInput              pens_;
};

}
