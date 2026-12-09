#pragma once

#include "odo_dma_pointer_pair.h"
#include "../../execution/guest_cycle_clock.h"
#include "../../socs/raster_scan_clock.h"

#include <cstdint>

namespace cerfcore {

class OdoAudioDmaRing : public OdoDmaPointerPair {
public:
    using OdoDmaPointerPair::OdoDmaPointerPair;

    void OnReady() override;

    void     WriteHalf(uint32_t addr, uint16_t value) override;
    uint16_t ReadHalf(uint32_t addr) override;

    void SetEnabled(bool enabled);
    void CatchUp();

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override;

protected:
    static constexpr uint32_t kPageSamples  = 1024u;
    static constexpr uint32_t kPages        = 2u;
    static constexpr uint32_t kPageBytes    = kPageSamples * sizeof(uint16_t);
    static constexpr uint32_t kSampleRateHz = 22050u;

    virtual const char* PortName() const   = 0;
    virtual uint16_t    DoneBit() const    = 0;
    virtual uint16_t    OverrunBit() const = 0;
    virtual void        OnStreamStart()    = 0;
    virtual void        OnStreamStop()     = 0;
    virtual void        OnStreamDrop()     = 0;
    virtual void        OnPageStart(uint32_t, uint32_t) {}
    virtual void        OnTransfer(uint32_t page_pa, uint32_t from_sample, uint32_t to_sample) = 0;

private:
    static constexpr GuestCycleClock::Rate kSampleClock{kSampleRateHz, 1u};

    static RasterFrame RingFrame();

    void     ResetLine();
    bool     PlaceGrid(uint32_t offset, uint64_t phase, uint64_t phase_den);
    void     RequireScan(bool placed, const char* what);
    void     StartRing(uint32_t offset);
    uint64_t NextEdgeCycle();
    void     ArmPageEnd();
    void     OnPageEnd();
    uint32_t Played() const;
    void     Settle();
    uint32_t PageAddress();
    uint32_t Offset() const;
    uint16_t LiveAddressLow();
    void     OnRateChange();

    GuestCycleClock*        clock_           = nullptr;
    GuestCycleClock::Event* event_           = nullptr;
    NarrowRasterScanClock   scan_;
    bool                    running_         = false;
    uint32_t                page_            = 0;
    uint64_t                page_start_tick_ = 0;
    uint32_t                done_            = 0;
    uint32_t                offset_          = 0;
};

}
