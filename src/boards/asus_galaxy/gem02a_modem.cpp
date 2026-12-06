#include "gem02a_modem.h"

#include "../../peripherals/serial/at_decimal.h"
#include "../../peripherals/serial/serial_line.h"

#include <cerfcore/state/state_stream.h>

#include <algorithm>
#include <array>
#include <cctype>

namespace cerfcore {
namespace {

constexpr size_t kMaxCommandBytes = 512;

// The OEM RIL sends these settings in its compound startup command. They
// configure services or unsolicited reports that require an active network.
constexpr std::array<std::string_view, 15> kStartupSettings = {
    "+CRC=1", "+CR=1", "+CMOD=0", "+FCLASS=0", "+CSSN=0,1", "+COLP=1",
    "+CCWA=1", "+CMGF=0", "+CSCS=\"UCS2\"", "+CNMI=2,2,2,1,0",
    "+XDNOABORT=1", "+XCALLSTAT=1", "+CUSD=1", "+CGATT=0", "+COPS=2",
};

}

void Gem02aModem::OnGuestTx(const uint8_t* data, size_t size) {
    for (size_t i = 0; i < size; ++i) Receive(data[i]);
}

void Gem02aModem::OnBreak(bool on) {
    if (!on) return;
    command_.clear();
    overflow_ = false;
}

void Gem02aModem::ResendModemInputs() {
    uart_->SetModemInputs(true, true, false, false);
}

void Gem02aModem::PostRestore() { ResendModemInputs(); }

void Gem02aModem::Reset() {
    command_.clear();
    overflow_ = false;
    echo_ = verbose_ = true;
    quiet_ = false;
    error_mode_ = registration_mode_ = packet_registration_mode_ = 0;
    functionality_ = 1;
    ResendModemInputs();
}

void Gem02aModem::Receive(uint8_t byte) {
    if (echo_) uart_->PushRx(&byte, 1);
    if (byte == '\r') {
        if (overflow_) Reply(Result::Error);
        else if (command_.starts_with("AT")) Reply(Execute(std::string_view(command_).substr(2)));
        command_.clear();
        overflow_ = false;
        return;
    }
    if (byte == '\b' && !command_.empty()) {
        command_.pop_back();
        return;
    }
    if (byte <= ' ' || byte > '~') return;
    if (command_.size() == kMaxCommandBytes) {
        overflow_ = true;
        return;
    }
    command_.push_back(static_cast<char>(std::toupper(byte)));
}

Gem02aModem::Result Gem02aModem::Execute(std::string_view command) {
    // V.250 basic commands may be concatenated directly before extended commands.
    const auto extended = command.find('+');
    const std::string basic(command.substr(0, extended));
    for (size_t i = 0; i < basic.size();) {
        const char verb = basic[i++];
        unsigned value = 0;
        switch (verb) {
        case 'Z':
            if (!ReadAtValue(basic, i, 0, value)) return Result::Error;
            echo_ = verbose_ = true;
            quiet_ = false;
            error_mode_ = registration_mode_ = packet_registration_mode_ = 0;
            break;
        case 'E':
            if (!ReadAtValue(basic, i, 1, value)) return Result::Error;
            echo_ = value != 0;
            break;
        case 'Q':
            if (!ReadAtValue(basic, i, 1, value)) return Result::Error;
            quiet_ = value != 0;
            break;
        case 'V':
            if (!ReadAtValue(basic, i, 1, value)) return Result::Error;
            verbose_ = value != 0;
            break;
        case 'X':
            if (!ReadAtValue(basic, i, 4, value)) return Result::Error;
            break;
        case 'S':
            if (std::string_view(basic).substr(i, 3) != "0=0") return Result::Error;
            i += 3;
            break;
        case '&': {
            if (i == basic.size()) return Result::Error;
            const char setting = basic[i++];
            if (setting != 'C' && setting != 'D' && setting != 'W') return Result::Error;
            if (!ReadAtValue(basic, i, setting == 'W' ? 0u : 1u, value)) return Result::Error;
            break;
        }
        case 'D':
        case 'A':
            return Result::NoCarrier;
        case 'H':
        case ';':
            break;
        default:
            return Result::Error;
        }
    }

    if (extended == std::string_view::npos) return Result::Ok;
    command.remove_prefix(extended);
    while (!command.empty()) {
        const auto end = command.find(';');
        const Result result = ExecuteExtended(command.substr(0, end));
        if (result != Result::Ok || end == std::string_view::npos) return result;
        command.remove_prefix(end + 1);
    }
    return Result::Ok;
}

Gem02aModem::Result Gem02aModem::ExecuteExtended(std::string_view command) {
    if (std::ranges::find(kStartupSettings, command) != kStartupSettings.end()) return Result::Ok;

    const size_t suffix = command.find_first_of("=?");
    const auto name = command.substr(0, suffix);
    const auto args = suffix == std::string_view::npos ? std::string_view{} : command.substr(suffix);
    const auto set_mode = [args](uint8_t& mode, char max) {
        if (args.size() != 2 || args[0] != '=' || args[1] < '0' || args[1] > max) return false;
        mode = static_cast<uint8_t>(args[1] - '0');
        return true;
    };

    if (name == "+CREG" || name == "+CGREG") {
        auto& mode = name == "+CREG" ? registration_mode_ : packet_registration_mode_;
        if (args == "?") {
            Send("\r\n" + std::string(name) + ": " + std::to_string(mode) + ",0\r\n");
            return Result::Ok;
        }
        if (args == "=?") {
            Send("\r\n" + std::string(name) + ": (0-2)\r\n");
            return Result::Ok;
        }
        return set_mode(mode, '2') ? Result::Ok : Result::Error;
    }
    if (name == "+CMEE") return set_mode(error_mode_, '2') ? Result::Ok : Result::Error;
    if (name == "+CFUN") {
        if (args == "?") Send("\r\n+CFUN: " + std::to_string(functionality_) + "\r\n");
        else if (args == "=?") Send("\r\n+CFUN: (0,1,4)\r\n");
        else if (args == "=0" || args == "=1" || args == "=4") functionality_ = static_cast<uint8_t>(args[1] - '0');
        else return Result::Error;
        return Result::Ok;
    }
    if (command == "+CSQ") Send("\r\n+CSQ: 99,99\r\n");
    else if (command == "+CGATT?") Send("\r\n+CGATT: 0\r\n");
    else if (command == "+COPS?") Send("\r\n+COPS: 2\r\n");
    else if (command == "+CGMM") Send("\r\nGEM02A\r\n");
    else if (command == "+CGMI") Send("\r\nASUS\r\n");
    else if (name == "+CPIN" || name == "+CIMI" || name == "+CRSM" || name == "+CSIM" ||
             name == "+CPBS" || name == "+CPBR" || name == "+CPMS") return Result::NoSim;
    else return Result::Error;
    return Result::Ok;
}

void Gem02aModem::Reply(Result result) {
    if (quiet_) return;
    switch (result) {
    case Result::Ok: Send(verbose_ ? "\r\nOK\r\n" : "0\r"); return;
    case Result::NoCarrier: Send(verbose_ ? "\r\nNO CARRIER\r\n" : "3\r"); return;
    case Result::NoSim:
        if (error_mode_ != 0) {
            Send(error_mode_ == 1 ? "\r\n+CME ERROR: 10\r\n" : "\r\n+CME ERROR: SIM not inserted\r\n");
            return;
        }
        [[fallthrough]];
    case Result::Error: Send(verbose_ ? "\r\nERROR\r\n" : "4\r"); return;
    }
}

void Gem02aModem::Send(std::string_view text) {
    uart_->PushRx(reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

void Gem02aModem::Save(StateWriter& w) const {
    w.Write<uint32_t>("gem02a_command_size", static_cast<uint32_t>(command_.size()));
    w.WriteBytes("gem02a_command", command_.data(), command_.size());
    w.Write("gem02a_overflow", overflow_);
    w.Write("gem02a_echo", echo_);
    w.Write("gem02a_quiet", quiet_);
    w.Write("gem02a_verbose", verbose_);
    w.Write("gem02a_error_mode", error_mode_);
    w.Write("gem02a_functionality", functionality_);
    w.Write("gem02a_registration", registration_mode_);
    w.Write("gem02a_packet_registration", packet_registration_mode_);
}

void Gem02aModem::Restore(StateReader& r) {
    if (!r.Remaining()) return;  // Saves made before the onboard GSM modem was modeled.
    uint32_t size = 0;
    r.Read("gem02a_command_size", size);
    if (size > kMaxCommandBytes) r.Reject("GEM02A command size %u is out of range", size);
    command_.resize(size);
    r.ReadBytes("gem02a_command", command_.data(), size);
    r.Read("gem02a_overflow", overflow_);
    r.Read("gem02a_echo", echo_);
    r.Read("gem02a_quiet", quiet_);
    r.Read("gem02a_verbose", verbose_);
    r.Read("gem02a_error_mode", error_mode_);
    r.Read("gem02a_functionality", functionality_);
    r.Read("gem02a_registration", registration_mode_);
    r.Read("gem02a_packet_registration", packet_registration_mode_);
}

}
