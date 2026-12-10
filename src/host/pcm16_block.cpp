#include "pcm16_block.h"

#include <cerfcore/core/byte_order.h>

namespace cerfcore {

int16_t* Pcm16Block::Decode(const uint8_t* bytes, size_t count) {
    samples_.resize(count);
    for (size_t i = 0; i < count; ++i)
        samples_[i] = static_cast<int16_t>(cerf::le::U16(bytes, i * sizeof(int16_t)));
    return samples_.data();
}

void Pcm16Block::Encode(uint8_t* bytes) const {
    for (size_t i = 0; i < samples_.size(); ++i)
        cerf::le::Put16(bytes + i * sizeof(int16_t), static_cast<uint16_t>(samples_[i]));
}

}
