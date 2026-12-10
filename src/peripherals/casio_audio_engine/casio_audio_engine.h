#pragma once

#include "../../execution/guest_cycle_clock.h"
#include "../../host/paced_wave_out.h"
#include "../../socs/oscillator_ticks.h"

#include <cstdint>
#include <string>
#include <vector>

namespace cerfcore {

class AudioActivity;
class CerfEmulator;
class StateReader;
class StateWriter;

struct CasioAudioEngineLayout {
    uint32_t    run             = 0u;
    uint32_t    status          = 0u;
    uint32_t    start_low       = 0u;
    uint32_t    start_high      = 0u;
    uint32_t    end_low         = 0u;
    uint32_t    next_start_low  = 0u;
    uint32_t    next_start_high = 0u;
    uint32_t    next_end_low    = 0u;
    uint32_t    unit_shift      = 0u;
    uint32_t    slot_bytes      = 0u;
    const char* log_tag         = "";
};

struct CasioAudioFormat {
    uint32_t rate_hz  = 0u;
    uint16_t channels = 0u;
};

class CasioAudioEngineHost {
public:
    virtual CasioAudioFormat TransferFormat(bool record)                              = 0;
    virtual bool             StatusClearsOnRead() const                               = 0;
    virtual bool             SpeakerOn() const                                        = 0;
    virtual void             DriveLines(bool switched, bool ended)                    = 0;
    virtual uint32_t         CopySamplesOut(uint32_t pa, uint8_t* dst, uint32_t size) = 0;

protected:
    ~CasioAudioEngineHost() = default;
};

class CasioAudioCapture {
public:
    virtual void     Open(uint32_t rate_hz)                                       = 0;
    virtual void     Fill(uint8_t* slots, uint32_t count, uint32_t slot_bytes)    = 0;
    virtual uint32_t CopySamplesIn(uint32_t pa, const uint8_t* src, uint32_t size) = 0;

protected:
    ~CasioAudioCapture() = default;
};

class CasioAudioEngine {
public:
    CasioAudioEngine(CerfEmulator& emu, CasioAudioEngineHost& host, CasioAudioCapture* capture,
                     const CasioAudioEngineLayout& layout);

    void Attach();
    void Shutdown();

    bool Owns(uint32_t addr) const;
    bool Read(uint32_t addr, uint16_t& value);
    bool Write(uint32_t addr, uint16_t value);

    void Save(StateWriter& w, const std::string& prefix);
    void Restore(StateReader& r, const std::string& prefix);
    void PostRestore();
    void Reset();

private:
    struct Buffer {
        uint16_t start_low  = 0u;
        uint16_t start_high = 0u;
        uint16_t end_low    = 0u;
    };

    uint32_t Start(const Buffer& buffer) const;
    uint32_t End(const Buffer& buffer) const;
    uint32_t FrameBytes() const { return layout_.slot_bytes * channels_; }
    uint32_t Frames(const Buffer& buffer);

    void     StartTransfer(bool record);
    void     Begin(const Buffer& buffer);
    uint32_t TakeSlots();
    void     Advance(uint32_t frames);
    void     Feed();
    void     Record();
    void     OnEvent();
    void     Stop();
    void     EndStream();
    void     Rearm();
    void     DriveLines();

    static void SaveBuffer(StateWriter& w, const std::string& prefix, const Buffer& buffer);
    static void RestoreBuffer(StateReader& r, const std::string& prefix, Buffer& buffer);

    CerfEmulator&                emu_;
    CasioAudioEngineHost&        host_;
    CasioAudioCapture*           capture_;
    const CasioAudioEngineLayout layout_;
    AudioActivity*               activity_ = nullptr;
    GuestCycleClock*             clock_    = nullptr;
    GuestCycleClock::Event*      event_    = nullptr;
    OscillatorTicks              ticks_;
    PacedWaveOut                 out_;
    std::vector<uint8_t>         slots_;
    std::vector<uint8_t>         samples_;
    Buffer                       current_;
    Buffer                       next_;
    uint16_t                     run_           = 0u;
    uint16_t                     status_        = 0u;
    uint16_t                     channels_      = 1u;
    uint32_t                     rate_hz_       = 0u;
    uint32_t                     capture_hz_    = 0u;
    uint64_t                     end_tick_      = 0u;
    uint64_t                     feed_tick_     = 0u;
    uint32_t                     cursor_        = 0u;
    uint32_t                     unread_frames_ = 0u;
    bool                         next_armed_    = false;
    bool                         running_       = false;
    bool                         recording_     = false;
    bool                         streaming_     = false;
};

}
