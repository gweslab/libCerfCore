#pragma once

#include <cerfcore/core/service.h>
#include "../../host/pcm16_block.h"
#include "../../host/wave_in_fifo.h"
#include "sa1111_l3_codec.h"

#include <cstdint>

namespace cerfcore {

class Sa1111AudioSwitch;

class Sa1111SacHostInput : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override;
    void OnReady() override;
    void OnShutdown() override;

    void SetRate(uint64_t fs_num, uint64_t fs_den);
    void Take(uint8_t* dst, uint32_t words);
    void Clear();
    void SetSerialFormat(Sa1111SerialFormat format) { format_ = format; }

private:
    WaveInFifo         mic_;
    Sa1111AudioSwitch* switch_ = nullptr;
    Sa1111L3Codec*       codec_  = nullptr;
    Pcm16Block           pcm_;
    uint32_t             rate_   = 0;
    Sa1111SerialFormat   format_ = Sa1111SerialFormat::I2s;
};

}
