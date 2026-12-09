#include "uda1344_playback_dsp.h"

#include "../../host/audio_gain.h"

#include <algorithm>
#include <cmath>

namespace cerfcore {

namespace {

constexpr double kPi = 3.14159265358979323846;

constexpr uint8_t kVolumeUnityUpTo  = 1u;
constexpr uint8_t kVolumeSilentFrom = 62u;

constexpr uint8_t kModeFlat = 0u;
constexpr uint8_t kModeMax  = 3u;

constexpr double kBassStepDb     = 2.0;
constexpr double kBassMinCapDb   = 18.0;
constexpr double kBassMaxCapDb   = 24.0;
constexpr double kTrebleStepDb   = 2.0;

constexpr double kToneReferenceHz  = 44100.0;
constexpr double kBassCornerMinHz  = 250.0;
constexpr double kBassCornerMaxHz  = 300.0;
constexpr double kTrebleCornerMinHz = 3000.0;
constexpr double kTrebleCornerMaxHz = 1500.0;

constexpr double kEmphasisZeroSeconds = 15e-6;
constexpr double kEmphasisPoleSeconds = 50e-6;
constexpr double kEmphasisRatesHz[4]  = {0.0, 32000.0, 44100.0, 48000.0};

constexpr uint32_t kSoftMuteSamples = 1024u;

constexpr double kSampleMax = 32767.0;
constexpr double kSampleMin = -32768.0;

double VolumeGain(uint8_t volume) {
    if (volume <= kVolumeUnityUpTo) return 1.0;
    if (volume >= kVolumeSilentFrom) return 0.0;
    return audio_gain::Linear(-static_cast<double>(volume - kVolumeUnityUpTo));
}

double BassDb(uint8_t mode, uint8_t bass) {
    if (mode == kModeFlat) return 0.0;
    const double cap = mode == kModeMax ? kBassMaxCapDb : kBassMinCapDb;
    return std::min(kBassStepDb * bass, cap);
}

double TrebleDb(uint8_t mode, uint8_t treble) {
    if (mode == kModeFlat) return 0.0;
    return kTrebleStepDb * treble;
}

double PrewarpedTan(double corner_hz) { return std::tan(kPi * corner_hz / kToneReferenceHz); }

}

double Uda1344PlaybackDsp::Section::Run(const OnePole& f, double x) {
    const double y = f.b0 * x + f.b1 * x1 - f.a1 * y1;
    x1 = x;
    y1 = y;
    return y;
}

void Uda1344PlaybackDsp::Configure(const Uda1344DacSettings& settings) {
    const bool   max_mode = settings.mode == kModeMax;
    const double k_bass   = PrewarpedTan(max_mode ? kBassCornerMaxHz : kBassCornerMinHz);
    const double k_treble = PrewarpedTan(max_mode ? kTrebleCornerMaxHz : kTrebleCornerMinHz);
    bass_low_pass_    = OnePole{k_bass / (1.0 + k_bass), k_bass / (1.0 + k_bass), (k_bass - 1.0) / (k_bass + 1.0)};
    treble_high_pass_ = OnePole{1.0 / (1.0 + k_treble), -1.0 / (1.0 + k_treble), (k_treble - 1.0) / (k_treble + 1.0)};
    bass_extra_       = audio_gain::Linear(BassDb(settings.mode, settings.bass)) - 1.0;
    treble_extra_     = audio_gain::Linear(TrebleDb(settings.mode, settings.treble)) - 1.0;

    emphasis_on_ = settings.emphasis != 0u;
    if (emphasis_on_) {
        const double c   = 2.0 * kEmphasisRatesHz[settings.emphasis & 3u];
        const double den = 1.0 + c * kEmphasisPoleSeconds;
        emphasis_ = OnePole{(1.0 + c * kEmphasisZeroSeconds) / den, (1.0 - c * kEmphasisZeroSeconds) / den,
                            (1.0 - c * kEmphasisPoleSeconds) / den};
    }

    volume_gain_ = VolumeGain(settings.volume);
    mute_        = settings.mute;
}

void Uda1344PlaybackDsp::Reset() {
    for (Channel& ch : channels_) ch = Channel{};
    mute_step_ = mute_ ? kSoftMuteSamples : 0u;
}

double Uda1344PlaybackDsp::NextMuteFactor() {
    if (mute_ && mute_step_ < kSoftMuteSamples) ++mute_step_;
    if (!mute_ && mute_step_ > 0u) --mute_step_;
    return 0.5 * (1.0 + std::cos(kPi * static_cast<double>(mute_step_) / kSoftMuteSamples));
}

void Uda1344PlaybackDsp::Process(int16_t* samples, uint32_t frames) {
    for (uint32_t f = 0; f < frames; ++f) {
        const double gain = volume_gain_ * NextMuteFactor();
        for (uint32_t c = 0; c < kChannels; ++c) {
            Channel& ch = channels_[c];
            double   x  = samples[f * kChannels + c];
            if (emphasis_on_) x = ch.emphasis.Run(emphasis_, x);
            x += bass_extra_ * ch.bass.Run(bass_low_pass_, x);
            x += treble_extra_ * ch.treble.Run(treble_high_pass_, x);
            const double y = std::clamp(std::nearbyint(x * gain), kSampleMin, kSampleMax);
            samples[f * kChannels + c] = static_cast<int16_t>(y);
        }
    }
}

}
