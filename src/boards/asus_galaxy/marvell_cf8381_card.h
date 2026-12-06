#pragma once

#include "../../peripherals/pcmcia/pcmcia_card.h"
#include "../../net/network_backend.h"
#include "marvell_cf8381_boot.h"

#include <array>
#include <deque>
#include <memory>
#include <vector>

namespace cerfcore {

class MarvellCf8381Card final : public PcmciaCard {
public:
    using PcmciaCard::PcmciaCard;

    std::string DisplayName() const override;
    PcmciaVoltageSense VoltageSense() const override;
    bool HoldsReadyBusyInReset() const override;
    const char* SaveId() const override;
    void PowerOn() override;
    void PowerOff() override;
    ~MarvellCf8381Card() override;
    void OnShutdown() override;
    void StopHostIo() override;
    uint8_t ReadAttribute8(uint32_t offset) override;
    void WriteAttribute8(uint32_t offset, uint8_t value) override;
    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override;
    uint8_t ReadCommon8(uint32_t) override;
    uint16_t ReadCommon16(uint32_t) override;
    void WriteCommon8(uint32_t, uint8_t) override;
    void WriteCommon16(uint32_t, uint16_t) override;
    uint8_t ReadIo8(uint32_t offset) override;
    uint16_t ReadIo16(uint32_t offset) override;
    void WriteIo8(uint32_t offset, uint8_t value) override;
    void WriteIo16(uint32_t offset, uint16_t value) override;
    bool Iois16(uint32_t) override;
    bool InputAcknowledge(uint32_t) override;

private:
    inline static constexpr uint16_t kTxReady = 0x01u;
    inline static constexpr uint16_t kRxReady = 0x02u;
    inline static constexpr uint16_t kResponseReady = 0x08u;
    inline static constexpr uint16_t kAllInterrupts = 0x1Fu;
    inline static constexpr uint16_t kCommandHeaderBytes = 8u;
    inline static constexpr uint16_t kRadioOn = 1u;
    inline static constexpr uint16_t kRadioControlMask = 7u;  // Radio state and preamble selection.
    inline static constexpr uint16_t kInfrastructureBss = 1u;
    inline static constexpr uint16_t kDefaultRtsThreshold = 2347u;
    inline static constexpr uint16_t kDefaultFragmentationThreshold = 2346u;
    inline static constexpr uint16_t kMaxResponseBytes = 3072u;
    inline static constexpr uint16_t kTxDescriptorBytes = 24u;
    inline static constexpr uint16_t kRxDescriptorBytes = 16u;
    inline static constexpr uint16_t kMaxRxPackets = 16u;
    inline static constexpr uint16_t kMacReceive = 0x0001u;
    inline static constexpr uint16_t kMacTransmit = 0x0002u;

    void Reset();
    void PushByte(uint8_t value);
    void SubmitCommand();
    void RunFirmwareCommand(uint16_t command, uint16_t request_size);
    uint16_t WriteHardwareSpec();
    uint16_t WriteRadioControlResponse();
    bool AccessPointRequested() const;
    uint16_t WriteAuthenticateResponse(uint16_t request_size);
    uint16_t WriteAssociationResponse(uint16_t request_size);
    uint16_t WriteDeauthenticateResponse(uint16_t request_size);
    uint16_t WriteMibResponse();
    uint16_t WriteRssiResponse();
    uint16_t WriteMacControlResponse(uint16_t request_size);
    void Disconnect();
    void AttachNetwork();
    void DetachNetwork();
    void QueueReceive(std::vector<uint8_t> packet);
    void PushTransmitByte(uint8_t value);
    void SubmitTransmit();
    uint16_t ReceiveLength() const;
    uint8_t PopReceiveByte();
    void AcknowledgeReceive();
    uint16_t WriteScanResponse();
    uint8_t PopResponseByte();
    bool InterruptPending() const;
    void UpdateIrq();

    MarvellCf8381Boot boot_;
    std::shared_ptr<uint8_t> receive_token_;
    std::array<uint8_t, 2048> command_{};
    std::array<uint8_t, kMaxResponseBytes> response_{};
    std::array<uint8_t, kTxDescriptorBytes + cerf::inet::kEthMaxFrameSize + 1u> tx_data_{};
    std::deque<std::vector<uint8_t>> rx_packets_;
    uint16_t host_status_ = 0;
    uint16_t host_mask_ = kAllInterrupts;
    uint16_t command_written_ = 0;
    uint16_t command_length_ = 0;
    uint16_t card_interrupt_ = 0;
    uint16_t response_length_ = 0;
    uint16_t response_read_ = 0;
    uint16_t radio_control_ = kRadioOn;
    uint16_t mac_control_ = kMacReceive | kMacTransmit;
    uint16_t bss_type_ = kInfrastructureBss;
    uint16_t rts_threshold_ = kDefaultRtsThreshold;
    uint16_t fragmentation_threshold_ = kDefaultFragmentationThreshold;
    uint16_t tx_sequence_ = 0u;
    uint16_t tx_status_ = 0u;
    uint16_t tx_length_ = 0u;
    uint16_t tx_written_ = 0u;
    uint16_t rx_read_ = 0u;
    bool associated_ = false;
    uint8_t config_option_ = 0;
    uint8_t config_status_ = 0;
};

}
