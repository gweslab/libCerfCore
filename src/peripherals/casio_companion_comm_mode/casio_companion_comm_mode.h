#pragma once

#include "../casio_companion_block/casio_companion_block.h"

#include <atomic>
#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

class CasioCompanionCommMode : public CasioCompanionBlock<0x8000u, 0x20u> {
public:
    static constexpr uint32_t kNoDockSocket = 0x0007u;

    void   PowerOn();
    Access Read(uint32_t companion_off, uint32_t& out) const;
    Access Write(uint32_t companion_off, uint32_t value);

    void SetModemLevel(bool level) { modem_level_.store(level, std::memory_order_release); }
    void SetDockSocket(uint32_t socket);
    bool IrqPending() const;

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    uint32_t Pending() const;

    uint32_t              dock_control_ = 0u;
    std::atomic<uint32_t> mask_{0u};
    uint32_t              word14_       = 0u;
    std::atomic<bool>     modem_level_{false};
    std::atomic<uint32_t> dock_socket_{kNoDockSocket};
    std::atomic<bool>     socket_changed_{false};
};

}
