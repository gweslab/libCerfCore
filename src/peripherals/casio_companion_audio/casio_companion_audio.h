#pragma once

#include "casio_companion_audio_timeline.h"
#include "casio_companion_capture.h"
#include "casio_companion_speaker.h"

#include "../../execution/guest_cycle_clock.h"
#include "../casio_companion_block/casio_companion_block.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>

namespace cerfcore {

class CerfEmulator;
class StateWriter;
class StateReader;

class CasioCompanionAudio : public CasioCompanionBlock<0x0880u, 0x0050u> {
public:
    explicit CasioCompanionAudio(CerfEmulator& emu) : timeline_(emu) {}

    void Init(CerfEmulator& emu, std::function<void()> on_irq_change);
    void Shutdown();
    void PowerOn();

    Access ReadHalf (uint32_t off, uint32_t& out);
    Access WriteHalf(uint32_t off, uint16_t  value);
    Access ReadWord (uint32_t off, uint32_t& out);
    Access WriteWord(uint32_t off, uint32_t  value);

    void SetRateDoubler(bool on);

    bool IrqPending() const {
        return status_8A8_.load(std::memory_order_acquire) != 0u;
    }

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);
    void PostRestore();

private:
    static constexpr uint16_t kStatusBlockDone = 0x1u;
    static constexpr uint16_t kStatusStopped   = 0x2u;

    static constexpr uint32_t kOffCtrl880    = 0x0880u;
    static constexpr uint32_t kOffEnable884  = 0x0884u;
    static constexpr uint32_t kEnableBusyBit = 0x4u;
    static constexpr uint32_t kHalfMask      = 0xFFFFu;
    static constexpr uint32_t kOffFormat888  = 0x0888u;
    static constexpr uint32_t kOffChan890    = 0x0890u;
    static constexpr uint32_t kChanPlay      = 0x2u;
    static constexpr uint32_t kChanCapture   = 0x1u;
    static constexpr uint32_t kOffStrobe898  = 0x0898u;
    static constexpr uint32_t kOffRemote89C  = 0x089Cu;
    static constexpr uint32_t kRemoteWritable = 0x3Cu;
    static constexpr uint32_t kOffLatch8A0   = 0x08A0u;
    static constexpr uint32_t kOffStatus8A8  = 0x08A8u;
    static constexpr uint32_t kOffDescLo     = 0x08B0u;
    static constexpr uint32_t kOffDescHi     = 0x08BCu;
    static constexpr uint32_t kOffGate8C4    = 0x08C4u;
    static constexpr uint32_t kOffAckL8C8    = 0x08C8u;
    static constexpr uint32_t kOffAckR8CC    = 0x08CCu;

    static constexpr uint32_t kRateSelectMask  = 0x70u;
    static constexpr uint16_t kBitsPerSample   = 16u;
    static constexpr uint32_t kDescAddressMask = 0x1FFFFFFCu;
    static constexpr uint32_t kDescWordBytes   = 4u;

    struct DmaBlock {
        uint32_t pa     = 0;
        uint32_t length = 0;
    };

    static constexpr uint32_t kDescCurStart  = 0;
    static constexpr uint32_t kDescCurEnd    = 1;
    static constexpr uint32_t kDescNextStart = 2;
    static constexpr uint32_t kDescNextEnd   = 3;

    bool Running() const { return (reg_8A0_ & 0x1u) != 0u; }
    bool PlayEnabled() const { return (reg_890_ & kChanPlay) != 0u; }
    bool CaptureEnabled() const { return (reg_890_ & kChanCapture) != 0u; }
    bool Streaming() const { return PlayEnabled() || CaptureEnabled(); }
    uint16_t Channels() const { return (reg_888_ & 0x2u) != 0u ? 1u : 2u; }

    uint32_t FrameBytes() const;
    uint32_t RequireRate(uint32_t select, bool doubler) const;
    DmaBlock RequireDescriptor(uint32_t start, uint32_t end, bool capture) const;
    void     OnLatchWrite(uint32_t value, uint32_t keep_mask);
    void     OnChannelWrite(uint32_t value);
    void     FollowStreamFormat();
    void     StartStream();
    void     QueueDescriptor(uint32_t start_index);
    void     RestartHostOutput();
    void     OnRateChange();
    void     OnBlockEnd();

    CerfEmulator* emu_ = nullptr;
    std::function<void()> on_irq_change_;
    CasioCompanionSpeaker speaker_;
    CasioCompanionCapture mic_;

    GuestCycleClock*            clock_ = nullptr;
    CasioCompanionAudioTimeline timeline_;

    mutable std::mutex mtx_;

    uint32_t reg_880_ = 0;
    uint32_t reg_884_ = 0;
    uint32_t reg_888_ = 0;
    uint32_t reg_890_ = 0;
    uint32_t reg_898_ = 0;
    uint32_t reg_89C_ = 0;
    uint32_t reg_8A0_ = 0;
    uint32_t desc_[4] = {};
    uint32_t reg_8C4_ = 0;
    uint32_t reg_8C8_ = 0;
    uint32_t reg_8CC_ = 0;
    bool     rate_doubler_ = false;

    std::atomic<uint16_t> status_8A8_{0};

    uint32_t rate_hz_     = 0;
    uint16_t channels_    = 0;
    bool     capture_     = false;
};

}
