#include "casio_jx530_audio.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>
#include "../../core/board_parts.h"
#include "../../socs/vr41xx/vr41xx_audio_switch.h"
#include "casio_jx530_asic.h"
#include "casio_jx530_interrupts.h"
#include "casio_jx530_lcd_controller_part_id.h"

namespace cerfcore {

REGISTER_SERVICE(CasioJx530Audio);

namespace {

constexpr uint32_t kOffReg0A2  = 0x00A2u;
constexpr uint32_t kOffReg0A4  = 0x00A4u;
constexpr uint32_t kOffReg804  = 0x0804u;
constexpr uint32_t kOffControl = 0x0880u;
constexpr uint32_t kOffReg884  = 0x0884u;
constexpr uint32_t kOffFormat  = 0x0888u;

constexpr uint16_t kReg0AxBits    = 0x0011u;
constexpr uint16_t kControlBits   = 0x003Eu;
constexpr uint16_t kReg884Bits    = 0x0003u;
constexpr uint16_t kFormatBits    = 0x0022u;
constexpr uint16_t kFormatMono    = 0x0002u;
constexpr uint16_t kFormatHighRate = 0x0020u;

constexpr uint16_t kRateField = 0x0030u;
constexpr uint32_t kRateShift = 4u;
constexpr uint32_t kRates[]   = {8000u, 22050u, 44100u, 11025u};
constexpr uint32_t kHighRate  = 32000u;

CasioAudioEngineLayout Jx530Layout() {
    CasioAudioEngineLayout layout;
    layout.run             = 0x0800u;
    layout.status          = 0x0808u;
    layout.start_low       = 0x080Cu;
    layout.start_high      = 0x0810u;
    layout.end_low         = 0x0814u;
    layout.next_start_low  = 0x0818u;
    layout.next_start_high = 0x081Cu;
    layout.next_end_low    = 0x0820u;
    layout.unit_shift      = 0u;
    layout.slot_bytes      = 2u;
    layout.log_tag         = "CasioJx530Audio";
    return layout;
}

}

CasioJx530Audio::CasioJx530Audio(CerfEmulator& emu) : Service(emu), engine_(emu, *this, nullptr, Jx530Layout()) {}

bool CasioJx530Audio::ShouldRegister() { return emu_.Get<BoardParts>().Has(PartId::CasioJx530LcdController); }

void CasioJx530Audio::OnReady() {
    interrupts_ = &emu_.Get<CasioJx530Interrupts>();
    engine_.Attach();
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) { Reset(); });
}

void CasioJx530Audio::OnShutdown() { engine_.Shutdown(); }

bool CasioJx530Audio::Owns(uint32_t off) const {
    return engine_.Owns(off) || off == kOffReg0A2 || off == kOffReg0A4 || off == kOffReg804 || off == kOffControl ||
           off == kOffReg884 || off == kOffFormat;
}

bool CasioJx530Audio::ReadHalf(uint32_t off, uint16_t& value) {
    switch (off) {
    case kOffReg0A4:
        value = reg_0a4_;
        return true;
    case kOffReg804:
        value = 0u;
        return true;
    case kOffControl:
        value = control_;
        return true;
    case kOffReg884:
        value = reg_884_;
        return true;
    case kOffFormat:
        value = format_;
        return true;
    default:
        return engine_.Read(off, value);
    }
}

bool CasioJx530Audio::WriteHalf(uint32_t off, uint16_t value) {
    switch (off) {
    case kOffReg0A2:
        if ((value & ~kReg0AxBits) != 0u) return false;
        reg_0a2_ = value;
        return true;
    case kOffReg0A4:
        if ((value & ~kReg0AxBits) != 0u) return false;
        reg_0a4_ = value;
        return true;
    case kOffControl: {
        if ((value & ~kControlBits) != 0u) return false;
        const bool speaker_changed = ((control_ ^ value) & kControlSpeaker) != 0u;
        control_                   = value;
        if (speaker_changed) control_listeners_.Call();
        return true;
    }
    case kOffReg884:
        if ((value & ~kReg884Bits) != 0u) return false;
        reg_884_ = value;
        return true;
    case kOffFormat:
        if ((value & ~kFormatBits) != 0u) return false;
        format_ = value;
        return true;
    default:
        return engine_.Write(off, value);
    }
}

CasioAudioFormat CasioJx530Audio::TransferFormat(bool) {
    const uint32_t code      = (control_ & kRateField) >> kRateShift;
    const bool     high_rate = (format_ & kFormatHighRate) != 0u;
    if (high_rate && code != 0u) {
        emu_.Get<Fatal>().Die("CasioJx530Audio: transfer starts with rate code %u and 0x888 bit 5 set", code);
    }
    const uint16_t channels = (format_ & kFormatMono) != 0u ? 1u : 2u;
    return CasioAudioFormat{high_rate ? kHighRate : kRates[code], channels};
}

bool CasioJx530Audio::SpeakerOn() const { return emu_.Get<Vr41xxAudioSwitch>().SpeakerOn(); }

void CasioJx530Audio::DriveLines(bool switched, bool ended) { interrupts_->SetAudioLines(switched, ended); }

uint32_t CasioJx530Audio::CopySamplesOut(uint32_t pa, uint8_t* dst, uint32_t size) {
    return emu_.Get<CasioJx530Asic>().CopyMemoryOut(pa, dst, size);
}

void CasioJx530Audio::Reset() {
    engine_.Reset();
    const bool speaker_was_on = SpeakerPathOn();
    control_ = 0u;
    reg_884_ = 0u;
    format_  = 0u;
    reg_0a2_ = 0u;
    reg_0a4_ = 0u;
    if (speaker_was_on) control_listeners_.Call();
}

void CasioJx530Audio::SaveState(StateWriter& w) {
    w.Write("audio_control", control_);
    w.Write("audio_reg_884", reg_884_);
    w.Write("audio_format", format_);
    w.Write("audio_reg_0a2", reg_0a2_);
    w.Write("audio_reg_0a4", reg_0a4_);
    engine_.Save(w, "audio_engine_");
}

void CasioJx530Audio::RestoreState(StateReader& r) {
    r.Read("audio_control", control_);
    r.Read("audio_reg_884", reg_884_);
    r.Read("audio_format", format_);
    r.Read("audio_reg_0a2", reg_0a2_);
    r.Read("audio_reg_0a4", reg_0a4_);
    engine_.Restore(r, "audio_engine_");
}

void CasioJx530Audio::PostRestore() {
    engine_.PostRestore();
    control_listeners_.Call();
}

}
