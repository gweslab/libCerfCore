#pragma once

#include "../serial/serial_endpoint.h"
#include "../serial/serial_endpoint_port.h"
#include <cerfcore/host/keyboard_map.h>
#include <cerfcore/host/machine_keyboard.h>

#include <bitset>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace cerfcore {

class CerfEmulator;

class StowawayKeyboard : public SerialEndpoint, public MachineKeyboard {
public:
    static constexpr uint8_t kKeyCount = 128u;

    explicit StowawayKeyboard(CerfEmulator& emu) : emu_(emu) {}

    static const std::vector<KeyBinding>& Table();

    void Plug(SerialEndpointPort& port, SerialPlugCause cause);
    void Unplug(SerialEndpointPort& port, SerialPlugCause cause);

    std::string ObjectId() const override;
    std::string ObjectName() const override;
    const std::vector<KeyBinding>& Bindings() const override { return Table(); }
    bool        Key(uint8_t vk, bool key_up) override;
    bool        Held(uint8_t vk) const override;
    bool        Available() const override;

    void OnGuestTx(const uint8_t* data, size_t n) override;
    void OnControlLines(bool dtr, bool rts) override;
    void OnBreak(bool on) override;
    void OnOpen() override;
    void OnClose() override;
    void ResendModemInputs() override;
    void PostRestore() override;
    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;

    bool KeyFrozen(uint8_t vk, bool key_up);

private:
    struct PowerChange {
        bool power_edge = false;
        bool released   = false;
    };

    bool        KeyCode(uint8_t code, bool key_up);
    void        PowerOff();
    PowerChange PowerOffLocked();
    void        Publish(PowerChange change);
    bool ReleaseAllLocked();
    void DriveLinesLocked();

    CerfEmulator&           emu_;
    mutable std::mutex      mtx_;
    bool                    dtr_ = false;
    bool                    rts_ = false;
    std::bitset<kKeyCount>  held_;
};

}
