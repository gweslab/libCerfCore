#include "asus_galaxy_io_expander.h"
#include "asus_galaxy_family_id.h"
#include "../../socs/pxa27x/pxa27x_gpio.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {
namespace {

constexpr uint8_t kSlaveAddress = 0x21u;
constexpr uint16_t kCardDetect = 1u << 9u;
constexpr uint32_t kInterruptGpio = 10u;
constexpr uint16_t kPulledUpInputs = 0xFFFFu;
constexpr uint8_t kRegisterMask = 7u;
constexpr uint8_t kSecondPort = 1u;
constexpr uint8_t kInput = 0u;
constexpr uint8_t kOutput = 2u;
constexpr uint8_t kPolarity = 4u;
constexpr uint8_t kConfiguration = 6u;

uint16_t PortMask(unsigned shift) { return static_cast<uint16_t>(0xFFu << shift); }

void WritePort(uint16_t& word, unsigned shift, uint8_t value) {
    word = static_cast<uint16_t>((word & ~PortMask(shift)) | (uint16_t(value) << shift));
}

}

bool AsusGalaxyIoExpander::ShouldRegister() {
    return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
}

void AsusGalaxyIoExpander::OnReady() { UpdateInterrupt(); }

bool AsusGalaxyIoExpander::MatchesAddress(uint8_t address) const { return address == kSlaveAddress; }

void AsusGalaxyIoExpander::TxnStart(uint8_t) {
    port_ = command_;
    awaiting_command_ = true;
}

bool AsusGalaxyIoExpander::TxnWriteByte(uint8_t, uint8_t byte) {
    if (awaiting_command_) {
        if (byte > kRegisterMask) return false;
        port_ = command_ = byte;
        awaiting_command_ = false;
        return true;
    }
    const unsigned shift = 8u * (port_ & kSecondPort);
    switch (port_ & ~kSecondPort) {
    case kOutput:   WritePort(output_, shift, byte); break;
    case kPolarity: WritePort(polarity_, shift, byte); break;
    case kConfiguration: {
        const auto previous = direction_;
        WritePort(direction_, shift, byte);
        const auto new_inputs = direction_ & ~previous;
        observed_ = static_cast<uint16_t>((observed_ & ~new_inputs) | (InputPins() & new_inputs));
        UpdateInterrupt();
        break;
    }
    }
    port_ ^= kSecondPort;
    return true;
}

uint8_t AsusGalaxyIoExpander::TxnReadByte(uint8_t) {
    const uint8_t pair = port_ & ~kSecondPort;
    const unsigned shift = 8u * (port_ & kSecondPort);
    port_ ^= kSecondPort;
    switch (pair) {
    case kInput: {
        const uint16_t inputs = InputPins();
        WritePort(observed_, shift, static_cast<uint8_t>(inputs >> shift));
        UpdateInterrupt();
        const uint16_t levels = static_cast<uint16_t>((inputs & direction_) | (output_ & ~direction_));
        return static_cast<uint8_t>((levels ^ polarity_) >> shift);
    }
    case kOutput:        return static_cast<uint8_t>(output_ >> shift);
    case kPolarity:      return static_cast<uint8_t>(polarity_ >> shift);
    case kConfiguration:return static_cast<uint8_t>(direction_ >> shift);
    }
    return 0xFFu;
}

uint16_t AsusGalaxyIoExpander::InputPins() const {
    const uint16_t low = pressed_front_keys_ | (card_present_ ? kCardDetect : 0u);
    return static_cast<uint16_t>(kPulledUpInputs & ~low);
}

void AsusGalaxyIoExpander::SetCardPresent(bool present) {
    card_present_ = present;
    UpdateInterrupt();
}

void AsusGalaxyIoExpander::SetFrontKeyPressed(FrontKey key, bool pressed) {
    const auto pin = static_cast<uint16_t>(1u << static_cast<uint8_t>(key));
    if (pressed) pressed_front_keys_ |= pin;
    else         pressed_front_keys_ &= static_cast<uint16_t>(~pin);
    UpdateInterrupt();
}

void AsusGalaxyIoExpander::UpdateInterrupt() {
    emu_.Get<Pxa27xGpio>().SetInputLevel(kInterruptGpio, ((InputPins() ^ observed_) & direction_) == 0u);
}

void AsusGalaxyIoExpander::SaveState(StateWriter& w) {
    w.Write("expander_output", output_);
    w.Write("expander_polarity", polarity_);
    w.Write("expander_direction", direction_);
    w.Write("expander_observed", observed_);
    w.Write("expander_command", command_);
    w.Write("expander_port", port_);
    w.Write("expander_awaiting_command", awaiting_command_);
    w.Write("expander_card_present", card_present_);
}

void AsusGalaxyIoExpander::RestoreState(StateReader& r) {
    pressed_front_keys_ = 0u;
    if (r.Remaining() == 0u) {
        output_ = direction_ = observed_ = 0xFFFFu;
        polarity_ = command_ = port_ = 0;
        awaiting_command_ = true;
        card_present_ = false;
        return;
    }
    r.Read("expander_output", output_);
    r.Read("expander_polarity", polarity_);
    r.Read("expander_direction", direction_);
    r.Read("expander_observed", observed_);
    r.Read("expander_command", command_);
    r.Read("expander_port", port_);
    r.Read("expander_awaiting_command", awaiting_command_);
    r.Read("expander_card_present", card_present_);
    if (command_ > kRegisterMask || port_ > kRegisterMask)
        r.Reject("ASUS I2C expander command 0x%02X, port 0x%02X", command_, port_);
}

void AsusGalaxyIoExpander::PostRestore() { UpdateInterrupt(); }

REGISTER_SERVICE_AS(AsusGalaxyIoExpander, Pxa27xI2cDevice);

}
