#pragma once

#include <cerfcore/core/callback_list.h>
#include <cerfcore/core/service.h>
#include "../../peripherals/casio_audio_engine/casio_audio_engine.h"

#include <cstdint>
#include <functional>

namespace cerfcore {

class CasioJx530Interrupts;
class StateReader;
class StateWriter;

class CasioJx530Audio : public Service, CasioAudioEngineHost {
public:
    explicit CasioJx530Audio(CerfEmulator& emu);

    bool ShouldRegister() override;
    void OnReady() override;
    void OnShutdown() override;

    bool Owns(uint32_t off) const;
    bool ReadHalf(uint32_t off, uint16_t& value);
    bool WriteHalf(uint32_t off, uint16_t value);

    bool SpeakerPathOn() const { return (control_ & kControlSpeaker) != 0u; }
    void RegisterControlListener(std::function<void()> fn) { control_listeners_.Add(std::move(fn)); }

    void SaveState(StateWriter& w);
    void RestoreState(StateReader& r);
    void PostRestore();

private:
    static constexpr uint16_t kControlSpeaker = 0x0002u;

    CasioAudioFormat TransferFormat(bool record) override;
    bool             StatusClearsOnRead() const override { return true; }
    bool             SpeakerOn() const override;
    void             DriveLines(bool switched, bool ended) override;
    uint32_t         CopySamplesOut(uint32_t pa, uint8_t* dst, uint32_t size) override;

    void Reset();

    CasioAudioEngine      engine_;
    CasioJx530Interrupts* interrupts_ = nullptr;
    CallbackList<>        control_listeners_;
    uint16_t              control_ = 0u;
    uint16_t              reg_884_ = 0u;
    uint16_t              format_  = 0u;
    uint16_t              reg_0a2_ = 0u;
    uint16_t              reg_0a4_ = 0u;
};

}
