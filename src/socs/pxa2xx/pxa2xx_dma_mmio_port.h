#pragma once

#include "pxa2xx_dma_port.h"

#include <exception>
#include <functional>
#include <utility>

namespace cerfcore {

class Pxa2xxDmaMmioPort final : public Pxa2xxDmaPort {
public:
    Pxa2xxDmaMmioPort(bool receive, uint32_t fifo, std::function<bool()> request)
        : receive_(receive), fifo_(fifo), request_(std::move(request)) {}

    bool Receive() const override { return receive_; }
    uint32_t FifoAddress() const override { return fifo_; }
    bool BurstFifo() const override { return false; }
    bool RequestAsserted() const override { return request_(); }
    uint64_t NextRequestCycle(uint64_t now) override { return RequestAsserted() ? now : kNoRise; }
    void Settle(uint64_t) override {}
    void SetService(uint64_t, uint32_t, uint64_t) override {}
    uint64_t Moved() const override { return 0; }
    bool CycleOfMoved(uint64_t, uint64_t&) override { return false; }
    void TransmitBlock(uint32_t, uint32_t, bool) override { std::terminate(); }
    void ReceiveBlock(uint32_t, uint32_t) override { std::terminate(); }
    void Stopped(uint64_t, bool) override {}

private:
    bool receive_;
    uint32_t fifo_;
    std::function<bool()> request_;
};

}
