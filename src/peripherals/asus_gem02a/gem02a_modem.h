#pragma once

#include "../../peripherals/serial/serial_endpoint.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace cerfcore {

// The P525's serial GSM modem, with no SIM installed or cellular network attached.
class Gem02aModem final : public SerialEndpoint {
public:
    void OnGuestTx(const uint8_t* data, size_t size) override;
    void OnBreak(bool on) override;
    void ResendModemInputs() override;
    void PostRestore() override;

    void Reset();
    void Save(StateWriter& writer) const;
    void Restore(StateReader& reader);

private:
    enum class Result { Ok, Error, NoSim, NoCarrier };

    void Receive(uint8_t byte);
    Result Execute(std::string_view command);
    Result ExecuteExtended(std::string_view command);
    void Reply(Result result);
    void Send(std::string_view text);

    std::string command_;
    bool overflow_ = false;
    bool echo_ = true;
    bool quiet_ = false;
    bool verbose_ = true;
    uint8_t error_mode_ = 0;
    uint8_t functionality_ = 1;
    uint8_t registration_mode_ = 0;
    uint8_t packet_registration_mode_ = 0;
};

}
