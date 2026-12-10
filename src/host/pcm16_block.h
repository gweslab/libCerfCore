#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cerfcore {

class Pcm16Block {
public:
    int16_t* Decode(const uint8_t* bytes, size_t count);
    size_t   Count() const { return samples_.size(); }
    void     Encode(uint8_t* bytes) const;

private:
    std::vector<int16_t> samples_;
};

}
