#include "casio_audio_engine.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/instance_threads.h>
#include <cerfcore/state/state_stream.h>
#include "../../host/audio_activity.h"

#include <algorithm>

namespace cerfcore {

namespace {

constexpr uint16_t kPlay       = 0x0001u;
constexpr uint16_t kRecord     = 0x0002u;
constexpr uint16_t kSwitched   = 0x0001u;
constexpr uint16_t kEnded      = 0x0002u;
constexpr uint16_t kStatusBits = kSwitched | kEnded;

constexpr uint32_t kPhysicalMask = 0x1FFFFFFFu;
constexpr uint32_t kSampleBytes  = 2u;
constexpr uint32_t kFeedFrames   = 256u;
constexpr uint16_t kSampleBits   = 16u;

}

CasioAudioEngine::CasioAudioEngine(CerfEmulator& emu, CasioAudioEngineHost& host, CasioAudioCapture* capture,
                                   const CasioAudioEngineLayout& layout)
    : emu_(emu), host_(host), capture_(capture), layout_(layout), ticks_(emu, false) {}

void CasioAudioEngine::Attach() {
    clock_  = &emu_.Get<GuestCycleClock>();
    event_  = clock_->Add([this] { OnEvent(); });
    ticks_.Attach(1u, 1u);
    clock_->RegisterRateListener([this] {
        ticks_.Rescale();
        Rearm();
    });
    out_.Start(emu_.Get<Fatal>(), emu_.Get<InstanceThreads>(), emu_.TryGet<AudioOutputs>(), layout_.log_tag, 0u, 1u,
               kSampleBits);
    activity_ = &emu_.Get<AudioActivity>();
    activity_->NotePresent();
}

void CasioAudioEngine::Shutdown() { out_.Stop(); }

bool CasioAudioEngine::Owns(uint32_t addr) const {
    return addr == layout_.run || addr == layout_.status || addr == layout_.start_low || addr == layout_.start_high ||
           addr == layout_.end_low || addr == layout_.next_start_low || addr == layout_.next_start_high ||
           addr == layout_.next_end_low;
}

bool CasioAudioEngine::Read(uint32_t addr, uint16_t& value) {
    if (addr == layout_.run) {
        value = run_;
        return true;
    }
    if (addr != layout_.status) return false;
    value = status_;
    if (host_.StatusClearsOnRead()) {
        status_ = 0u;
        DriveLines();
    }
    return true;
}

bool CasioAudioEngine::Write(uint32_t addr, uint16_t value) {
    if (addr == layout_.run) {
        const bool record = (value & kRecord) != 0u;
        if ((value & ~(kPlay | kRecord)) != 0u || value == (kPlay | kRecord)) return false;
        if (record && capture_ == nullptr) return false;
        run_ = value;
        if (running_ && (value == 0u || record != recording_)) Stop();
        if (value != 0u && !running_) StartTransfer(record);
        return true;
    }
    if (addr == layout_.status) {
        if ((value & ~kStatusBits) != 0u || host_.StatusClearsOnRead()) return false;
        status_ = static_cast<uint16_t>(status_ & ~value);
        DriveLines();
        return true;
    }
    if (addr == layout_.start_low || addr == layout_.start_high || addr == layout_.end_low) {
        if (running_) return false;
        if (addr == layout_.start_low)       current_.start_low  = value;
        else if (addr == layout_.start_high) current_.start_high = value;
        else                                 current_.end_low    = value;
        return true;
    }
    if (addr == layout_.next_start_low) {
        next_.start_low = value;
        return true;
    }
    if (addr == layout_.next_start_high) {
        next_.start_high = value;
        return true;
    }
    if (addr == layout_.next_end_low) {
        next_.end_low = value;
        next_armed_   = true;
        return true;
    }
    return false;
}

void CasioAudioEngine::Save(StateWriter& w, const std::string& prefix) {
    w.Write((prefix + "run").c_str(), run_);
    w.Write((prefix + "status").c_str(), status_);
    SaveBuffer(w, prefix + "current_", current_);
    SaveBuffer(w, prefix + "next_", next_);
    w.Write((prefix + "next_armed").c_str(), next_armed_);
    w.Write((prefix + "running").c_str(), running_);
    w.Write((prefix + "recording").c_str(), recording_);
    w.Write((prefix + "rate_hz").c_str(), rate_hz_);
    w.Write((prefix + "capture_hz").c_str(), capture_hz_);
    w.Write((prefix + "end_tick").c_str(), end_tick_);
    w.Write((prefix + "cursor").c_str(), cursor_);
    w.Write((prefix + "unread_frames").c_str(), unread_frames_);
    w.Write((prefix + "feed_tick").c_str(), feed_tick_);
    ticks_.Save(w, (prefix + "ticks_").c_str());
    w.Write((prefix + "channels").c_str(), channels_);
}

void CasioAudioEngine::Restore(StateReader& r, const std::string& prefix) {
    r.Read((prefix + "run").c_str(), run_);
    r.Read((prefix + "status").c_str(), status_);
    RestoreBuffer(r, prefix + "current_", current_);
    RestoreBuffer(r, prefix + "next_", next_);
    r.Read((prefix + "next_armed").c_str(), next_armed_);
    r.Read((prefix + "running").c_str(), running_);
    r.Read((prefix + "recording").c_str(), recording_);
    r.Read((prefix + "rate_hz").c_str(), rate_hz_);
    r.Read((prefix + "capture_hz").c_str(), capture_hz_);
    r.Read((prefix + "end_tick").c_str(), end_tick_);
    r.Read((prefix + "cursor").c_str(), cursor_);
    r.Read((prefix + "unread_frames").c_str(), unread_frames_);
    r.Read((prefix + "feed_tick").c_str(), feed_tick_);
    ticks_.Restore(r, (prefix + "ticks_").c_str());
    r.Read((prefix + "channels").c_str(), channels_);
}

void CasioAudioEngine::PostRestore() {
    out_.StopAudioOut();
    streaming_ = false;
    if (rate_hz_ != 0u) out_.SetFormat(rate_hz_, channels_, kSampleBits);
    if (running_ && recording_) capture_->Open(capture_hz_);
    Rearm();
    DriveLines();
}

void CasioAudioEngine::Reset() {
    Stop();
    run_        = 0u;
    status_     = 0u;
    current_    = Buffer{};
    next_       = Buffer{};
    next_armed_ = false;
    DriveLines();
}

void CasioAudioEngine::SaveBuffer(StateWriter& w, const std::string& prefix, const Buffer& buffer) {
    w.Write((prefix + "start_low").c_str(), buffer.start_low);
    w.Write((prefix + "start_high").c_str(), buffer.start_high);
    w.Write((prefix + "end_low").c_str(), buffer.end_low);
}

void CasioAudioEngine::RestoreBuffer(StateReader& r, const std::string& prefix, Buffer& buffer) {
    r.Read((prefix + "start_low").c_str(), buffer.start_low);
    r.Read((prefix + "start_high").c_str(), buffer.start_high);
    r.Read((prefix + "end_low").c_str(), buffer.end_low);
}

uint32_t CasioAudioEngine::Start(const Buffer& buffer) const {
    return ((static_cast<uint32_t>(buffer.start_high) << 16) | buffer.start_low) << layout_.unit_shift;
}

uint32_t CasioAudioEngine::End(const Buffer& buffer) const {
    const uint32_t unit_mask = (1u << layout_.unit_shift) - 1u;
    return (((static_cast<uint32_t>(buffer.start_high) << 16) | buffer.end_low) << layout_.unit_shift) | unit_mask;
}

uint32_t CasioAudioEngine::Frames(const Buffer& buffer) {
    const uint32_t start = Start(buffer);
    const uint32_t end   = End(buffer);
    const uint32_t bytes = end >= start ? end - start + 1u : 0u;
    if (bytes == 0u || bytes % FrameBytes() != 0u) {
        emu_.Get<Fatal>().Die("%s: buffer 0x%08X-0x%08X, %u channels", layout_.log_tag, start, end, channels_);
    }
    return bytes / FrameBytes();
}

void CasioAudioEngine::StartTransfer(bool record) {
    const CasioAudioFormat format  = host_.TransferFormat(record);
    const bool             changed = format.rate_hz != rate_hz_ || format.channels != channels_;
    recording_ = record;
    channels_  = format.channels;
    if (record) {
        capture_hz_ = format.rate_hz;
        capture_->Open(capture_hz_);
    } else if (changed) {
        rate_hz_ = format.rate_hz;
        out_.SetFormat(rate_hz_, channels_, kSampleBits);
    }
    ticks_.SetOscRate(format.rate_hz, 1u);
    running_  = true;
    end_tick_ = ticks_.Now();
    Begin(current_);
}

void CasioAudioEngine::Begin(const Buffer& buffer) {
    const uint32_t frames = Frames(buffer);
    cursor_               = Start(buffer) & kPhysicalMask;
    unread_frames_        = frames;
    feed_tick_            = end_tick_;
    end_tick_ += frames;
    if (recording_) {
        Rearm();
        return;
    }
    if (!streaming_) {
        out_.BeginAudioOut();
        streaming_ = true;
    }
    Feed();
}

uint32_t CasioAudioEngine::TakeSlots() {
    const uint32_t frames = std::min(unread_frames_, kFeedFrames);
    const uint32_t bytes  = frames * FrameBytes();
    slots_.resize(bytes);
    if (host_.CopySamplesOut(cursor_, slots_.data(), bytes) != bytes) {
        emu_.Get<Fatal>().Die("%s: samples at PA 0x%08X are not in guest memory", layout_.log_tag, cursor_);
    }
    return frames;
}

void CasioAudioEngine::Advance(uint32_t frames) {
    cursor_ += frames * FrameBytes();
    unread_frames_ -= frames;
    feed_tick_ += frames;
}

void CasioAudioEngine::Feed() {
    const uint32_t frames  = TakeSlots();
    const uint32_t samples = frames * channels_;
    const bool     audible = host_.SpeakerOn();
    samples_.assign(static_cast<size_t>(samples) * kSampleBytes, uint8_t{0u});
    if (audible) {
        for (uint32_t i = 0; i < samples; ++i) {
            std::copy_n(slots_.data() + static_cast<size_t>(i) * layout_.slot_bytes, kSampleBytes,
                        samples_.data() + static_cast<size_t>(i) * kSampleBytes);
        }
        activity_->MarkTx();
    }
    out_.QueueOutputInHostBlocks(samples_.data(), static_cast<uint32_t>(samples_.size()));
    Advance(frames);
    Rearm();
}

void CasioAudioEngine::Record() {
    const uint32_t frames = TakeSlots();
    capture_->Fill(slots_.data(), frames, layout_.slot_bytes);
    const uint32_t bytes = frames * FrameBytes();
    if (capture_->CopySamplesIn(cursor_, slots_.data(), bytes) != bytes) {
        emu_.Get<Fatal>().Die("%s: samples at PA 0x%08X are not in guest memory", layout_.log_tag, cursor_);
    }
    Advance(frames);
}

void CasioAudioEngine::OnEvent() {
    if (!running_) return;
    if (unread_frames_ != 0u) {
        if (!recording_) {
            Feed();
            return;
        }
        Record();
        if (unread_frames_ != 0u) {
            Rearm();
            return;
        }
    }
    if (next_armed_) {
        current_    = next_;
        next_armed_ = false;
        status_     = static_cast<uint16_t>(status_ | kSwitched);
        Begin(current_);
    } else {
        running_ = false;
        status_  = static_cast<uint16_t>(status_ | kEnded);
        EndStream();
    }
    DriveLines();
}

void CasioAudioEngine::Stop() {
    running_       = false;
    recording_     = false;
    unread_frames_ = 0u;
    clock_->Disarm(event_);
    if (streaming_) out_.StopAudioOut();
    streaming_ = false;
}

void CasioAudioEngine::EndStream() {
    if (streaming_) out_.FinishAudioOut();
    streaming_ = false;
}

void CasioAudioEngine::Rearm() {
    if (!running_) return;
    if (unread_frames_ == 0u) {
        ticks_.ArmAt(event_, end_tick_);
    } else if (recording_) {
        ticks_.ArmAt(event_, feed_tick_ + std::min(unread_frames_, kFeedFrames));
    } else {
        ticks_.ArmAt(event_, feed_tick_);
    }
}

void CasioAudioEngine::DriveLines() { host_.DriveLines((status_ & kSwitched) != 0u, (status_ & kEnded) != 0u); }

}
