#include "marvell_cf8381_card.h"

#include "../../core/deferred_jobs.h"
#include "../../net/virtual_access_point.h"
#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/log.h>

#include <algorithm>
#include <span>
#include <utility>

namespace cerfcore {

namespace {

constexpr uint16_t kGetHardwareSpec = 0x0003u;
constexpr uint16_t kScan = 0x0006u;
constexpr uint16_t kMulticastAddress = 0x0010u;
constexpr uint16_t kAuthenticate = 0x0011u;
constexpr uint16_t kManagementInformation = 0x0016u;
constexpr uint16_t kMacRegisterAccess = 0x0019u;
constexpr uint16_t kRadioControl = 0x001Cu;
constexpr uint16_t kTransmitPower = 0x001Eu;
constexpr uint16_t kReadRssi = 0x001Fu;
constexpr uint16_t kDataRate = 0x0022u;
constexpr uint16_t kDeauthenticate = 0x0024u;
constexpr uint16_t kMacControl = 0x0028u;
constexpr uint16_t kAssociate = 0x0050u;
constexpr uint16_t kSleepParameters = 0x0066u;
constexpr uint16_t kLegacyAssociateReply = 0x8012u;
constexpr uint16_t kResponseFlag = 0x8000u;
constexpr uint16_t kUnsupportedCommand = 0x0002u;
constexpr uint16_t kHardwareSpecBytes = 46u;
constexpr uint16_t kRadioControlBytes = 12u;
constexpr uint16_t kActionGet = 0u;
constexpr uint16_t kActionSet = 1u;
constexpr uint16_t kOemAuthenticateBytes = 20u;
constexpr uint16_t kMibBytes = 142u;
constexpr uint16_t kMibBssType = 0u;
constexpr uint16_t kMibRtsThreshold = 5u;
constexpr uint16_t kMibFragmentationThreshold = 8u;
constexpr uint16_t kRssiBytes = 16u;
constexpr uint16_t kScanRequestBytes = 72u;
constexpr uint16_t kScanReplyHeaderBytes = 33u;
constexpr char kWlanReceiver[] = "internal_wlan";

}

void MarvellCf8381Card::RunFirmwareCommand(uint16_t command, uint16_t request_size) {
    LOG(Pcmcia, "CF8381 firmware command 0x%04X (%u bytes)\n", command, request_size);
    response_.fill(0);
    response_read_ = 0;
    switch (command) {
    case kGetHardwareSpec:
        response_length_ = WriteHardwareSpec();
        break;
    case kScan:
        response_length_ = request_size == kScanRequestBytes ? WriteScanResponse() : 0u;
        break;
    case kAuthenticate:
        response_length_ = WriteAuthenticateResponse(request_size);
        break;
    case kManagementInformation:
        response_length_ = request_size == kMibBytes ? WriteMibResponse() : 0u;
        break;
    case kRadioControl:
        response_length_ = request_size == kRadioControlBytes ? WriteRadioControlResponse() : 0u;
        break;
    case kReadRssi:
        response_length_ = request_size == kRssiBytes ? WriteRssiResponse() : 0u;
        break;
    case kAssociate:
        response_length_ = WriteAssociationResponse(request_size);
        break;
    case kDeauthenticate:
        response_length_ = WriteDeauthenticateResponse(request_size);
        break;
    case kMacControl:
        response_length_ = WriteMacControlResponse(request_size);
        break;
    case kMulticastAddress:
    case kMacRegisterAccess:
    case kTransmitPower:
    case kDataRate:
    case kSleepParameters:
        response_length_ = 0u;
        break;
    default:
        emu_.Get<Fatal>().Die("CF8381: unsupported firmware command 0x%04X (%u bytes)", command, request_size);
    }
    if (!response_length_) {
        response_length_ = kCommandHeaderBytes;
        cerf::le::Put16(response_.data() + 6, kUnsupportedCommand);
    }
    cerf::le::Put16(response_.data(), command == kAssociate ? kLegacyAssociateReply : command | kResponseFlag);
    cerf::le::Put16(response_.data() + 2, response_length_);
    cerf::le::Put16(response_.data() + 4, cerf::le::U16(command_.data() + 4));
    card_interrupt_ |= kResponseReady;
    UpdateIrq();
}

uint16_t MarvellCf8381Card::WriteHardwareSpec() {
    const auto mac = emu_.Get<NetworkBackend>().MacForReceiver(kWlanReceiver, NetworkBackend::ReceiverKind::Ethernet);
    cerf::le::Put16(response_.data() + 10, 4u);
    cerf::le::Put16(response_.data() + 12, 1u);
    std::copy(mac.begin(), mac.end(), response_.begin() + 16);
    cerf::le::Put16(response_.data() + 22, 0x1000u);
    cerf::le::Put16(response_.data() + 24, 1u);
    cerf::le::Put32(response_.data() + 26, 0x00040066u);
    return kHardwareSpecBytes;
}

uint16_t MarvellCf8381Card::WriteRadioControlResponse() {
    const uint16_t action = cerf::le::U16(command_.data() + 8);
    if (action == kActionSet)
        radio_control_ = cerf::le::U16(command_.data() + 10) & kRadioControlMask;
    else if (action != kActionGet)
        return 0u;
    if (!(radio_control_ & kRadioOn)) Disconnect();
    cerf::le::Put16(response_.data() + 8, action);
    cerf::le::Put16(response_.data() + 10, radio_control_);
    return kRadioControlBytes;
}

bool MarvellCf8381Card::AccessPointRequested() const {
    const auto bssid = emu_.Get<VirtualAccessPoint>().Bssid();
    return std::equal(bssid.begin(), bssid.end(), command_.begin() + kCommandHeaderBytes);
}

uint16_t MarvellCf8381Card::WriteAuthenticateResponse(uint16_t request_size) {
    if (request_size < 15u || !(radio_control_ & kRadioOn) || command_[14] != 0u) return 0u;
    // The OEM NDIS driver sets open authentication using the current BSSID, which
    // is unset before the first association. Association checks the target BSSID.
    if (request_size != kOemAuthenticateBytes && !AccessPointRequested()) return 0u;
    std::copy_n(command_.begin() + kCommandHeaderBytes, request_size - kCommandHeaderBytes,
                response_.begin() + kCommandHeaderBytes);
    return request_size;
}

uint16_t MarvellCf8381Card::WriteAssociationResponse(uint16_t request_size) {
    if (request_size < 21u) return 0u;
    const auto& ap = emu_.Get<VirtualAccessPoint>();
    // The legacy response prefixes the information elements with a 16-bit length.
    constexpr uint16_t kFixedBytes = 16u;
    cerf::le::Put16(response_.data() + 8, ap.Capability());
    if (!(radio_control_ & kRadioOn) || !AccessPointRequested()) {
        cerf::le::Put16(response_.data() + 10, 1u);  // Unspecified association failure.
        return kFixedBytes;
    }
    cerf::le::Put16(response_.data() + 12, ap.AssociationId());
    const auto ies = ap.AssociationResponseElements();
    cerf::le::Put16(response_.data() + 14, static_cast<uint16_t>(ies.size()));
    std::copy(ies.begin(), ies.end(), response_.begin() + kFixedBytes);
    AttachNetwork();
    associated_ = true;
    return static_cast<uint16_t>(kFixedBytes + ies.size());
}

uint16_t MarvellCf8381Card::WriteDeauthenticateResponse(uint16_t request_size) {
    if ((request_size != 16u && request_size != 18u) || !AccessPointRequested()) return 0u;
    Disconnect();
    std::copy_n(command_.begin() + kCommandHeaderBytes, request_size - kCommandHeaderBytes,
                response_.begin() + kCommandHeaderBytes);
    return request_size;
}

uint16_t MarvellCf8381Card::WriteMibResponse() {
    const uint16_t action = cerf::le::U16(command_.data() + 8);
    const uint16_t oid = cerf::le::U16(command_.data() + 10);
    uint16_t* value;
    uint16_t value_bytes = 2u;
    switch (oid) {
    case kMibBssType:
        value = &bss_type_;
        value_bytes = 1u;
        break;
    case kMibRtsThreshold:
        value = &rts_threshold_;
        break;
    case kMibFragmentationThreshold:
        value = &fragmentation_threshold_;
        break;
    default:
        return 0u;
    }
    if (action == kActionSet) {
        if (cerf::le::U16(command_.data() + 12) != value_bytes) return 0u;
        *value = value_bytes == 1u ? command_[14] : cerf::le::U16(command_.data() + 14);
    } else if (action != kActionGet) {
        return 0u;
    }
    cerf::le::Put16(response_.data() + 8, action);
    cerf::le::Put16(response_.data() + 10, oid);
    cerf::le::Put16(response_.data() + 12, value_bytes);
    cerf::le::Put16(response_.data() + 14, *value);
    return kMibBytes;
}

uint16_t MarvellCf8381Card::WriteRssiResponse() {
    const auto& ap = emu_.Get<VirtualAccessPoint>();
    const auto noise = static_cast<uint16_t>(-ap.NoiseDbm());
    const auto snr = static_cast<uint16_t>(associated_ ? std::max(ap.SignalDbm() - ap.NoiseDbm(), 0) : 0);
    cerf::le::Put16(response_.data() + 8, snr);
    cerf::le::Put16(response_.data() + 10, noise);
    cerf::le::Put16(response_.data() + 12, snr);
    cerf::le::Put16(response_.data() + 14, noise);
    return kRssiBytes;
}

uint16_t MarvellCf8381Card::WriteMacControlResponse(uint16_t request_size) {
    constexpr uint16_t kBytes = 12u;
    if (request_size != kBytes) return 0u;
    mac_control_ = cerf::le::U16(command_.data() + 8);
    cerf::le::Put16(response_.data() + 8, mac_control_);
    return kBytes;
}

void MarvellCf8381Card::Disconnect() {
    associated_ = false;
    DetachNetwork();
    rx_packets_.clear();
    rx_read_ = 0u;
    card_interrupt_ &= ~(kTxReady | kRxReady);
}

void MarvellCf8381Card::AttachNetwork() {
    if (receive_token_) return;
    receive_token_ = std::make_shared<uint8_t>();
    auto& jobs = emu_.Get<DeferredJobs>();
    auto& backend = emu_.Get<NetworkBackend>();
    constexpr auto kEthernet = NetworkBackend::ReceiverKind::Ethernet;
    const auto mac = backend.MacForReceiver(kWlanReceiver, kEthernet);
    backend.AttachReceiver(kWlanReceiver, kEthernet,
        [this, &jobs, mac, token = std::weak_ptr(receive_token_)](const uint8_t* frame, size_t length) {
            if (length < cerf::inet::kEthHeaderSize || length > cerf::inet::kEthMaxFrameSize) return;
            if (!(frame[0] & 1u) && !std::equal(mac.begin(), mac.end(), frame)) return;
            std::vector<uint8_t> packet(kRxDescriptorBytes + length);
            cerf::le::Put16(packet.data(), 1u);
            packet[2] = 42u;  // Signal-to-noise ratio in dB.
            cerf::le::Put16(packet.data() + 4, static_cast<uint16_t>(length));
            packet[6] = 92u;  // Noise floor magnitude in dBm.
            cerf::le::Put32(packet.data() + 8, kRxDescriptorBytes);
            std::copy_n(frame, length, packet.begin() + kRxDescriptorBytes);
            jobs.PostToGuestThread([this, token, packet = std::move(packet)]() mutable {
                if (!token.expired()) QueueReceive(std::move(packet));
            });
        });
}

void MarvellCf8381Card::DetachNetwork() {
    if (!receive_token_) return;
    emu_.Get<NetworkBackend>().DetachReceiver(kWlanReceiver);
    receive_token_.reset();
}

void MarvellCf8381Card::QueueReceive(std::vector<uint8_t> packet) {
    if (!associated_ || !(mac_control_ & kMacReceive) || rx_packets_.size() >= kMaxRxPackets) return;
    const bool was_empty = rx_packets_.empty();
    rx_packets_.push_back(std::move(packet));
    if (was_empty) {
        card_interrupt_ |= kRxReady;
        UpdateIrq();
    }
}

void MarvellCf8381Card::PushTransmitByte(uint8_t value) {
    if (tx_written_ < tx_data_.size()) tx_data_[tx_written_++] = value;
}

void MarvellCf8381Card::SubmitTransmit() {
    tx_status_ = 0u;
    if (associated_ && (mac_control_ & kMacTransmit) &&
        tx_length_ >= kTxDescriptorBytes && tx_written_ >= tx_length_) {
        const uint32_t offset = cerf::le::U32(tx_data_.data() + 8);
        const uint16_t length = cerf::le::U16(tx_data_.data() + 12);
        if (offset >= kTxDescriptorBytes && offset <= tx_length_ &&
            length >= cerf::inet::kEthHeaderSize && length <= cerf::inet::kEthMaxFrameSize &&
            length <= tx_length_ - offset) {
            emu_.Get<NetworkBackend>().SendFrame(tx_data_.data() + offset, length);
            tx_status_ = 2u;
        }
    }
    card_interrupt_ |= kTxReady;
    UpdateIrq();
}

uint16_t MarvellCf8381Card::ReceiveLength() const {
    return rx_packets_.empty() ? 0u : static_cast<uint16_t>(rx_packets_.front().size());
}

uint8_t MarvellCf8381Card::PopReceiveByte() {
    return rx_read_ < ReceiveLength() ? rx_packets_.front()[rx_read_++] : 0u;
}

void MarvellCf8381Card::AcknowledgeReceive() {
    if (rx_packets_.empty()) return;
    rx_packets_.pop_front();
    rx_read_ = 0u;
    if (rx_packets_.empty()) card_interrupt_ &= ~kRxReady;
    else                     card_interrupt_ |= kRxReady;
    UpdateIrq();
}

uint16_t MarvellCf8381Card::WriteScanResponse() {
    auto& ap = emu_.Get<VirtualAccessPoint>();
    const auto bssid = ap.Bssid();
    const auto ssid = ap.Ssid();
    // The ASUS miniport uses the fixed-field CF8381 scan command and a
    // reply with a separate RSSI table before the BSS descriptors.
    const auto requested_bssid = std::span(command_).subspan<0x0B, 6>();
    const auto requested_ssid = std::span(command_).subspan<0x11, 32>();
    const auto channels = std::span(command_).subspan<0x34, 14>();
    const auto ssid_end = std::find(requested_ssid.begin(), requested_ssid.end(), 0u);
    const bool any_bssid = std::all_of(requested_bssid.begin(), requested_bssid.end(), [](uint8_t byte) { return byte == 0u; }) ||
                         std::all_of(requested_bssid.begin(), requested_bssid.end(), [](uint8_t byte) { return byte == 0xFFu; });
    const bool infrastructure = command_[0x0A] == 1u || command_[0x0A] == 3u;
    if (!(radio_control_ & kRadioOn) || !infrastructure ||
        std::find(channels.begin(), channels.end(), ap.Channel()) == channels.end() ||
        (!any_bssid && !std::equal(requested_bssid.begin(), requested_bssid.end(), bssid.begin())) ||
        (ssid_end != requested_ssid.begin() &&
         !std::equal(requested_ssid.begin(), ssid_end, ssid.begin(), ssid.end()))) {
        return kScanReplyHeaderBytes;
    }

    const auto ies = ap.InformationElements();
    constexpr uint16_t kBssFixedBytes = 18u;  // BSSID followed by fixed beacon fields.
    const auto descriptor_size = static_cast<uint16_t>(kBssFixedBytes + ies.size());
    cerf::le::Put16(response_.data() + 0x1E, descriptor_size + 2u);
    response_[0x20] = 1u;
    response_[0x0E] = static_cast<uint8_t>(std::clamp(-ap.SignalDbm() - 20, 0, 127));
    auto* descriptor = response_.data() + kScanReplyHeaderBytes;
    cerf::le::Put16(descriptor, descriptor_size);
    std::copy(bssid.begin(), bssid.end(), descriptor + 2);
    cerf::le::Put64(descriptor + 8, ap.TimestampUs());
    cerf::le::Put16(descriptor + 16, ap.BeaconPeriodTu());
    cerf::le::Put16(descriptor + 18, ap.Capability());
    std::copy(ies.begin(), ies.end(), descriptor + 20);
    return static_cast<uint16_t>(kScanReplyHeaderBytes + 2u + descriptor_size);
}

}
