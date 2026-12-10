#pragma once

#include <atomic>
#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

namespace cerf_vr41xx_piu_detail {

class Vr41xxPiuPageStatus {
public:
    static constexpr uint16_t kNoPage = 0xFFFFu;

    uint16_t Bits() const { return bits_.load(std::memory_order_acquire); }
    bool     Full() const;
    void     Present(uint16_t page);
    void     Lose(uint16_t page);
    uint16_t Ack(uint16_t bits);
    uint16_t OlderPageOvp(uint16_t next_page) const;
    void     Reset();

    void Save(StateWriter& w) const;
    void Restore(StateReader& r);

private:
    std::atomic<uint16_t> bits_{0};
    uint16_t              lost_page_ = kNoPage;
};

}

}
