#include "pr31x00_sib_capture.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/instance_threads.h>
#include "../../host/audio_activity.h"
#include "pr31x00_sib_codec.h"
#include "pr31500_id.h"
#include "pr31700_id.h"

namespace cerfcore {

namespace {

constexpr size_t kMicFifoBytes = 65536u;

}

bool Pr31x00SibCapture::ShouldRegister() {
    const std::string_view soc = emu_.Get<BoardContext>().GetSocId();
    return soc == SocId::Pr31500 || soc == SocId::Pr31700;
}

void Pr31x00SibCapture::OnReady() {
    codec_ = &emu_.Get<Pr31x00SibCodec>();
    mic_.Start(emu_.Get<InstanceThreads>(), emu_.TryGet<AudioInputs>(), "SibCapture", kMicFifoBytes);
}

void Pr31x00SibCapture::OnShutdown() {
    mic_.Stop();
}

void Pr31x00SibCapture::Request(uint32_t hz, uint16_t channels) {
    mic_.Request(hz, channels, 16);
}

void Pr31x00SibCapture::Clear() {
    mic_.Clear();
    ahead_.clear();
}

uint32_t Pr31x00SibCapture::Received(uint64_t rx_tick, bool sixteen_bit) {
    while (!ahead_.empty() && ahead_tick_ < rx_tick) {
        ahead_.pop_front();
        ++ahead_tick_;
    }
    if (ahead_.empty()) return Deliver(TakeHostGroup(sixteen_bit), true);
    const HostGroup group = ahead_.front();
    ahead_.pop_front();
    ++ahead_tick_;
    return Deliver(group, true);
}

uint32_t Pr31x00SibCapture::Ahead(uint64_t tick, uint64_t rx_tick, bool sixteen_bit) {
    if (ahead_.empty()) ahead_tick_ = rx_tick;
    while (ahead_tick_ + ahead_.size() <= tick) ahead_.push_back(TakeHostGroup(sixteen_bit));
    return Deliver(ahead_[static_cast<size_t>(tick - ahead_tick_)], false);
}

uint32_t Pr31x00SibCapture::TelecomReceived(bool sixteen_bit) {
    HostGroup group;
    group.sixteen_bit = sixteen_bit;
    codec_->ConvertInput(Pr31x00SibCircuit::Telecom, group.samples, sixteen_bit ? 2u : 4u, true);
    return Pack(group);
}

uint32_t Pr31x00SibCapture::Deliver(HostGroup group, bool received) {
    codec_->ConvertInput(Pr31x00SibCircuit::Sound, group.samples, group.sixteen_bit ? 2u : 4u, received);
    return Pack(group);
}

uint32_t Pr31x00SibCapture::Pack(const HostGroup& group) {
    uint8_t word[4];
    if (group.sixteen_bit) {
        for (uint32_t i = 0; i < 2u; ++i)
            cerf::be::Put16(word + i * 2u, static_cast<uint16_t>(group.samples[i]));
    } else {
        for (uint32_t i = 0; i < 4u; ++i)
            word[i] = static_cast<uint8_t>(static_cast<uint16_t>(group.samples[i]) >> 8);
    }
    return cerf::le::U32(word);
}

Pr31x00SibCapture::HostGroup Pr31x00SibCapture::TakeHostGroup(bool sixteen_bit) {
    HostGroup      group;
    const uint32_t count = sixteen_bit ? 2u : 4u;
    uint8_t        pcm[8] = {};
    if (mic_.Take(pcm, count * 2u) != 0u) emu_.Get<AudioActivity>().MarkRx();
    for (uint32_t i = 0; i < count; ++i)
        group.samples[i] = static_cast<int16_t>(cerf::le::U16(pcm, i * 2u));
    group.sixteen_bit = sixteen_bit;
    return group;
}

REGISTER_SERVICE(Pr31x00SibCapture);

}
