#include "marvell_cf8381_card.h"

#include "../pcmcia/pcmcia_slot.h"
#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/log.h>
#include <cerfcore/state/state_stream.h>

#include <iterator>
#include <span>

namespace cerfcore {

namespace {

constexpr uint32_t kWlanConfigOffset = 0x200;
constexpr uint32_t kWlanStatusOffset = kWlanConfigOffset + 2u;
constexpr uint8_t kConfigIrqPending = 0x02u;
constexpr uint8_t kConfigPowerDown = 0x04u;
constexpr uint8_t kConfigIoIs8 = 0x20u;
constexpr uint8_t kWritableConfigStatus = kConfigPowerDown | kConfigIoIs8;
constexpr uint32_t kIoDecodeMask = 0x7Fu;
constexpr uint32_t kHostStatus = 0x00u;
constexpr uint32_t kHostInterrupt = 0x02u;
constexpr uint32_t kHostMask = 0x04u;
constexpr uint32_t kRxFifo = 0x10u;
constexpr uint32_t kResponseFifo = 0x12u;
constexpr uint32_t kTxLength = 0x14u;
constexpr uint32_t kTxFifo = 0x16u;
constexpr uint32_t kCommandLength = 0x18u;
constexpr uint32_t kCommandFifo = 0x1Au;
constexpr uint32_t kProductId = 0x1Cu;
constexpr uint32_t kCardStatus = 0x20u;
constexpr uint32_t kCardInterrupt = 0x22u;
constexpr uint32_t kRxLength = 0x24u;
constexpr uint32_t kDownloadLength = 0x28u;
constexpr uint32_t kResponseLength = 0x30u;
constexpr uint32_t kScratch = 0x3Eu;
constexpr uint32_t kTxSequence = 0x40u;
constexpr uint32_t kTxStatus = 0x42u;
constexpr uint16_t kCommandReady = 0x04u;

constexpr uint8_t kWlanCis[] = {
    0x01, 0x03, 0xD9, 0x01, 0xFF,  // Device
    0x15, 0x15, 0x05, 0x00,        // Version 5.0, manufacturer and product
    'M', 'a', 'r', 'v', 'e', 'l', 'l', 0,
    '8', '0', '2', '.', '1', '1', ' ', 'C', 'F', 0, 0xFF,
    0x20, 0x04, 0xDB, 0x02, 0x64, 0x60,  // Manufacturer and card ID
    0x21, 0x02, 0x06, 0x00,              // Network function
    0x1A, 0x05, 0x01, 0x01, static_cast<uint8_t>(kWlanConfigOffset),
                static_cast<uint8_t>(kWlanConfigOffset >> 8), 0x03, // COR and CCSR at 0x200
    0x1B, 0x07, 0xC1, 0x41, 0x18, 0x67, 0x30, 0xFF, 0xFF, // 128 I/O ports, level IRQ
    0x14, 0x00,                          // No link to common memory
    0xFF,
};

}

std::string MarvellCf8381Card::DisplayName() const { return "Marvell CF8381"; }

PcmciaVoltageSense MarvellCf8381Card::VoltageSense() const { return {true, false, false}; }

bool MarvellCf8381Card::HoldsReadyBusyInReset() const { return false; }

const char* MarvellCf8381Card::SaveId() const { return "marvell_cf8381"; }

void MarvellCf8381Card::PowerOn() { Reset(); }

void MarvellCf8381Card::PowerOff() { Reset(); }

MarvellCf8381Card::~MarvellCf8381Card() { DetachNetwork(); }

void MarvellCf8381Card::OnShutdown() { DetachNetwork(); }

void MarvellCf8381Card::StopHostIo() { DetachNetwork(); }

uint8_t MarvellCf8381Card::ReadAttribute8(uint32_t offset) {
    if (offset == kWlanConfigOffset) return config_option_;
    if (offset == kWlanStatusOffset)
        return config_status_ | (InterruptPending() ? kConfigIrqPending : 0u);
    const uint32_t index = offset / 2u;
    return (offset & 1u) == 0u && index < std::size(kWlanCis)
        ? kWlanCis[index] : kBusFloat8;
}

void MarvellCf8381Card::WriteAttribute8(uint32_t offset, uint8_t value) {
    if (offset == kWlanConfigOffset) {
        if (value & 0x80u) Reset();
        else config_option_ = value;
    } else if (offset == kWlanStatusOffset) {
        config_status_ = value & kWritableConfigStatus;
        UpdateIrq();
    }
}

void MarvellCf8381Card::SaveState(StateWriter& w) {
    w.Write("config_option", config_option_);
    w.Write("host_status", host_status_);
    w.Write("host_mask", host_mask_);
    w.Write("command_length", command_length_);
    w.Write("command_written", command_written_);
    w.WriteBytes("command_data", command_.data(), command_written_);
    boot_.SaveState(w);
    w.Write("card_interrupt", card_interrupt_);
    w.Write("response_length", response_length_);
    w.Write("response_read", response_read_);
    w.WriteBytes("response_data", response_.data(), response_length_);
    w.Write("radio_control", radio_control_);
    w.Write("associated", associated_);
    w.Write("mac_control", mac_control_);
    w.Write("tx_sequence", tx_sequence_);
    w.Write("tx_status", tx_status_);
    w.Write("tx_length", tx_length_);
    w.Write("tx_written", tx_written_);
    w.WriteBytes("tx_data", tx_data_.data(), tx_written_);
    w.Write("rx_read", rx_read_);
    w.Write<uint16_t>("rx_packets", static_cast<uint16_t>(rx_packets_.size()));
    for (const auto& packet : rx_packets_) {
        w.Write<uint16_t>("rx_length", static_cast<uint16_t>(packet.size()));
        w.WriteBytes("rx_data", packet.data(), packet.size());
    }
    w.Write("bss_type", bss_type_);
    w.Write("rts_threshold", rts_threshold_);
    w.Write("fragmentation_threshold", fragmentation_threshold_);
    w.Write("config_status", config_status_);
}

void MarvellCf8381Card::RestoreState(StateReader& r) {
    Reset();
    r.Read("config_option", config_option_);
    r.Read("host_status", host_status_);
    r.Read("host_mask", host_mask_);
    r.Read("command_length", command_length_);
    r.Read("command_written", command_written_);
    if (command_written_ > command_.size()) r.Reject("CF8381 command FIFO length %u", command_written_);
    r.ReadBytes("command_data", command_.data(), command_written_);
    boot_.RestoreState(r);
    r.Read("card_interrupt", card_interrupt_);
    r.Read("response_length", response_length_);
    r.Read("response_read", response_read_);
    if ((card_interrupt_ & ~kAllInterrupts) != 0u || response_length_ > response_.size() ||
        response_read_ > response_length_)
        r.Reject("CF8381 interrupt 0x%04X or response FIFO length %u, read offset %u invalid",
                 card_interrupt_, response_length_, response_read_);
    r.ReadBytes("response_data", response_.data(), response_length_);
    r.Read("radio_control", radio_control_);
    if ((radio_control_ & ~kRadioControlMask) != 0u)
        r.Reject("CF8381 radio control 0x%04X", radio_control_);
    r.Read("associated", associated_);
    r.Read("mac_control", mac_control_);
    r.Read("tx_sequence", tx_sequence_);
    r.Read("tx_status", tx_status_);
    r.Read("tx_length", tx_length_);
    r.Read("tx_written", tx_written_);
    if (tx_written_ > tx_data_.size())
        r.Reject("CF8381 TX FIFO size %u", tx_written_);
    r.ReadBytes("tx_data", tx_data_.data(), tx_written_);
    r.Read("rx_read", rx_read_);
    uint16_t count = 0;
    r.Read("rx_packets", count);
    if (count > kMaxRxPackets) r.Reject("CF8381 RX queue length %u", count);
    for (uint16_t i = 0; i < count; ++i) {
        uint16_t packet_size = 0;
        r.Read("rx_length", packet_size);
        if (packet_size < kRxDescriptorBytes + cerf::inet::kEthHeaderSize ||
            packet_size > kRxDescriptorBytes + cerf::inet::kEthMaxFrameSize)
            r.Reject("CF8381 RX packet size %u", packet_size);
        auto& packet = rx_packets_.emplace_back(packet_size);
        r.ReadBytes("rx_data", packet.data(), packet.size());
    }
    if (rx_read_ > ReceiveLength()) r.Reject("CF8381 RX FIFO read offset %u", rx_read_);
    r.Read("bss_type", bss_type_);
    r.Read("rts_threshold", rts_threshold_);
    r.Read("fragmentation_threshold", fragmentation_threshold_);
    r.Read("config_status", config_status_);
    if (config_status_ & ~kWritableConfigStatus)
        r.Reject("CF8381 configuration status 0x%02X", config_status_);
}

void MarvellCf8381Card::PostRestore() {
    if (associated_) AttachNetwork();
    UpdateIrq();
}

uint8_t MarvellCf8381Card::ReadCommon8(uint32_t) { return kBusFloat8; }

uint16_t MarvellCf8381Card::ReadCommon16(uint32_t) { return 0xFFFFu; }

void MarvellCf8381Card::WriteCommon8(uint32_t, uint8_t) {}

void MarvellCf8381Card::WriteCommon16(uint32_t, uint16_t) {}

uint8_t MarvellCf8381Card::ReadIo8(uint32_t offset) {
    if (config_status_ & kConfigPowerDown) return kBusFloat8;
    offset &= kIoDecodeMask;
    if ((offset & ~1u) == kRxFifo) return PopReceiveByte();
    if ((offset & ~1u) == kResponseFifo) return PopResponseByte();
    return static_cast<uint8_t>(ReadIo16(offset & ~1u) >> ((offset & 1u) * 8u));
}

uint16_t MarvellCf8381Card::ReadIo16(uint32_t offset) {
    if (config_status_ & kConfigPowerDown) return 0xFFFFu;
    switch (offset & kIoDecodeMask) {
    case kHostStatus:     return host_status_;
    case kHostInterrupt:  return 0;
    case kHostMask:       return host_mask_;
    case kRxFifo: {
        const uint16_t low = PopReceiveByte();
        return low | (uint16_t(PopReceiveByte()) << 8u);
    }
    case kResponseFifo: {
        const uint16_t low = PopResponseByte();
        return low | (uint16_t(PopResponseByte()) << 8u);
    }
    case kTxLength:       return tx_length_;
    case kCommandLength:  return command_length_;
    case kProductId:      return 0x04u;
    case kCardStatus:     return (boot_.CommandReady() ? kCommandReady : 0u) |
                                 (associated_ ? kTxReady : 0u) |
                                 (rx_read_ < ReceiveLength() ? kRxReady : 0u) |
                                 (response_read_ < response_length_ ? kResponseReady : 0u);
    case kCardInterrupt:  return card_interrupt_;
    case kRxLength:       return ReceiveLength();
    case kDownloadLength: return boot_.RequestedBytes();
    case kResponseLength: return response_length_;
    case kScratch:        return uint16_t(boot_.Scratch()) << 8u;
    case kTxSequence:     return tx_sequence_;
    case kTxStatus:       return tx_status_;
    default:
        emu_.Get<Fatal>().Die("CF8381: unknown 16-bit I/O read at 0x%02X", offset);
    }
}

void MarvellCf8381Card::WriteIo8(uint32_t offset, uint8_t value) {
    if (config_status_ & kConfigPowerDown) return;
    offset &= kIoDecodeMask;
    const uint32_t reg = offset & ~1u;
    if (reg == kCommandFifo) {
        PushByte(value);
        return;
    }
    if (reg == kTxFifo) {
        PushTransmitByte(value);
        return;
    }
    const uint32_t shift = (offset & 1u) * 8u;
    if (reg == kHostInterrupt || reg == kCardInterrupt) {
        WriteIo16(reg, static_cast<uint16_t>(uint32_t(value) << shift));
    } else if (reg == kHostStatus || reg == kHostMask || reg == kCommandLength ||
               reg == kTxLength || reg == kTxSequence) {
        const uint16_t old_value = ReadIo16(reg);
        WriteIo16(reg, static_cast<uint16_t>((old_value & ~(0xFFu << shift)) | (uint32_t(value) << shift)));
    } else {
        emu_.Get<Fatal>().Die("CF8381: unknown 8-bit I/O write at 0x%02X = 0x%02X", offset, value);
    }
}

void MarvellCf8381Card::WriteIo16(uint32_t offset, uint16_t value) {
    if (config_status_ & kConfigPowerDown) return;
    switch (offset & kIoDecodeMask) {
    case kHostStatus:
        host_status_ = value;
        break;
    case kHostMask:
        host_mask_ = value & kAllInterrupts;
        UpdateIrq();
        break;
    case kHostInterrupt:
        if (value & kCommandReady) SubmitCommand();
        if (value & kTxReady) SubmitTransmit();
        if (value & kRxReady) AcknowledgeReceive();
        break;
    case kTxLength:
        tx_length_ = value;
        tx_written_ = 0;
        break;
    case kTxFifo:
        PushTransmitByte(static_cast<uint8_t>(value));
        PushTransmitByte(static_cast<uint8_t>(value >> 8u));
        break;
    case kCommandLength:
        command_length_ = value;
        command_written_ = 0;
        break;
    case kCommandFifo:
        PushByte(static_cast<uint8_t>(value));
        PushByte(static_cast<uint8_t>(value >> 8u));
        break;
    case kCardInterrupt:
        card_interrupt_ &= ~value;
        UpdateIrq();
        if ((value & kRxReady) && !rx_packets_.empty() && rx_read_ == 0u) {
            card_interrupt_ |= kRxReady;
            UpdateIrq();
        }
        break;
    case kTxSequence:
        tx_sequence_ = value;
        break;
    default:
        emu_.Get<Fatal>().Die("CF8381: unknown 16-bit I/O write at 0x%02X = 0x%04X", offset, value);
    }
}

bool MarvellCf8381Card::Iois16(uint32_t) { return !(config_status_ & kConfigIoIs8); }

bool MarvellCf8381Card::InputAcknowledge(uint32_t) { return false; }

void MarvellCf8381Card::Reset() {
    config_option_ = 0;
    config_status_ = 0;
    host_status_ = command_length_ = command_written_ = 0;
    host_mask_ = kAllInterrupts;
    card_interrupt_ = response_length_ = response_read_ = 0;
    radio_control_ = kRadioOn;
    mac_control_ = kMacReceive | kMacTransmit;
    bss_type_ = kInfrastructureBss;
    rts_threshold_ = kDefaultRtsThreshold;
    fragmentation_threshold_ = kDefaultFragmentationThreshold;
    tx_sequence_ = tx_status_ = tx_length_ = tx_written_ = 0u;
    Disconnect();
    boot_ = {};
    UpdateIrq();
}

void MarvellCf8381Card::PushByte(uint8_t value) {
    if (command_written_ < command_.size()) command_[command_written_++] = value;
}

void MarvellCf8381Card::SubmitCommand() {
    if (boot_.Running()) {
        const uint16_t size = cerf::le::U16(command_.data() + 2);
        if (size >= kCommandHeaderBytes && size <= command_written_ && size <= command_length_)
            RunFirmwareCommand(cerf::le::U16(command_.data()), size);
    } else {
        boot_.AcceptBlock(command_length_, std::span(command_).first(command_written_));
        if (boot_.Running()) LOG(Pcmcia, "CF8381 firmware download complete\n");
    }
}

uint8_t MarvellCf8381Card::PopResponseByte() {
    return response_read_ < response_length_ ? response_[response_read_++] : 0u;
}

bool MarvellCf8381Card::InterruptPending() const {
    return !(config_status_ & kConfigPowerDown) && (card_interrupt_ & ~host_mask_);
}

void MarvellCf8381Card::UpdateIrq() {
    if (!slot_) return;
    if (InterruptPending()) slot_->RaiseIrq();
    else slot_->ClearIrq();
}

}
