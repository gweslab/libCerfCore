#include <cerfcore/peripherals/peripheral_base.h>

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/cpu/emulated_memory.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include "../../peripherals/casio_audio_engine/casio_audio_engine.h"
#include "../../peripherals/peripheral_dispatcher.h"
#include "casio_cassiopeia_a10_audio_control.h"
#include "casio_cassiopeia_a10_audio_layout.h"
#include "casio_cassiopeia_a10_audio_status_clear.h"
#include "casio_cassiopeia_a10_family_id.h"
#include "casio_cassiopeia_a10_microphone.h"
#include "casio_cassiopeia_a10_request_lines.h"
#include "casio_cassiopeia_a10_speaker.h"

#include <cstdint>
#include <optional>

namespace cerfcore {

namespace {

constexpr uint32_t kRun       = 0x10000160u;
constexpr uint32_t kBlockEnd  = 0x1000017Eu;
constexpr uint16_t kRateField = 0x0030u;
constexpr uint32_t kRateShift = 4u;
constexpr uint32_t kNoRate    = 0u;
constexpr uint32_t kRates[]   = {8000u, 22050u, kNoRate, 11025u};

constexpr char kLogTag[] = "CasioCassiopeiaA10Audio";

CasioAudioEngineLayout Layout(uint32_t unit_shift, uint32_t slot_bytes) {
    CasioAudioEngineLayout layout;
    layout.run             = 0x10000160u;
    layout.status          = 0x10000164u;
    layout.start_low       = 0x10000170u;
    layout.start_high      = 0x10000172u;
    layout.end_low         = 0x10000174u;
    layout.next_start_low  = 0x10000178u;
    layout.next_start_high = 0x1000017Au;
    layout.next_end_low    = 0x1000017Cu;
    layout.unit_shift      = unit_shift;
    layout.slot_bytes      = slot_bytes;
    layout.log_tag         = kLogTag;
    return layout;
}

class CasioCassiopeiaA10AudioEngine : public Peripheral, CasioAudioEngineHost, CasioAudioCapture {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioCassiopeiaA10;
    }

    void OnReady() override {
        control_      = &emu_.Get<CasioCassiopeiaA10AudioControl>();
        requests_     = &emu_.Get<CasioCassiopeiaA10RequestLines>();
        status_clear_ = &emu_.Get<CasioCassiopeiaA10AudioStatusClear>();
        speaker_      = &emu_.Get<CasioCassiopeiaA10Speaker>();
        microphone_   = &emu_.Get<CasioCassiopeiaA10Microphone>();
        memory_       = &emu_.Get<EmulatedMemory>();
        const CasioCassiopeiaA10AudioLayout& layout = emu_.Get<CasioCassiopeiaA10AudioLayout>();
        CasioAudioEngineHost& host    = *this;
        CasioAudioCapture*    capture = this;
        engine_.emplace(emu_, host, capture, Layout(layout.UnitShift(), layout.SlotBytes()));
        engine_->Attach();
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) { engine_->Reset(); });
        emu_.Get<PeripheralDispatcher>().Register(this);
    }

    void OnShutdown() override { engine_->Shutdown(); }

    uint32_t MmioBase() const override { return kRun; }
    uint32_t MmioSize() const override { return kBlockEnd - kRun; }

    uint16_t ReadHalf(uint32_t addr) override {
        uint16_t value = 0u;
        if (!engine_->Read(addr, value)) HaltUnsupportedAccess("ReadHalf", addr, 0u);
        return value;
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        if (!engine_->Write(addr, value)) HaltUnsupportedAccess("WriteHalf", addr, value);
    }

    void SaveState(StateWriter& w) override { engine_->Save(w, ""); }
    void RestoreState(StateReader& r) override { engine_->Restore(r, ""); }
    void PostRestore() override { engine_->PostRestore(); }

private:
    CasioAudioFormat TransferFormat(bool) override {
        const uint32_t code = (control_->Value() & kRateField) >> kRateShift;
        if (kRates[code] == kNoRate) {
            emu_.Get<Fatal>().Die("CasioCassiopeiaA10AudioEngine: transfer starts with rate code %u", code);
        }
        return CasioAudioFormat{kRates[code], 1u};
    }

    bool StatusClearsOnRead() const override { return status_clear_->ClearsOnRead(); }
    bool SpeakerOn() const override { return speaker_->On(); }

    void DriveLines(bool switched, bool ended) override {
        requests_->Drive(CasioCassiopeiaA10Request::kAudioSwitched, switched);
        requests_->Drive(CasioCassiopeiaA10Request::kAudioEnded, ended);
    }

    uint32_t CopySamplesOut(uint32_t pa, uint8_t* dst, uint32_t size) override {
        return memory_->TryCopyOut(pa, dst, size);
    }
    uint32_t CopySamplesIn(uint32_t pa, const uint8_t* src, uint32_t size) override {
        return memory_->TryCopyIn(pa, src, size);
    }

    void Open(uint32_t rate_hz) override { microphone_->Open(rate_hz); }
    void Fill(uint8_t* slots, uint32_t count, uint32_t slot_bytes) override {
        microphone_->Fill(slots, count, slot_bytes);
    }

    CasioCassiopeiaA10AudioControl*     control_      = nullptr;
    CasioCassiopeiaA10RequestLines*     requests_     = nullptr;
    CasioCassiopeiaA10AudioStatusClear* status_clear_ = nullptr;
    const CasioCassiopeiaA10Speaker*    speaker_      = nullptr;
    CasioCassiopeiaA10Microphone*       microphone_   = nullptr;
    EmulatedMemory*                     memory_       = nullptr;
    std::optional<CasioAudioEngine>     engine_;
};

}

REGISTER_SERVICE(CasioCassiopeiaA10AudioEngine);

}
