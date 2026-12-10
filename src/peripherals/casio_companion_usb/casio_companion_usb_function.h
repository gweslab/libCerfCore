#pragma once

#include <cerfcore/core/callback_list.h>
#include "../usb/usb_device.h"
#include "../usb/usb_device_port.h"

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace cerfcore {

class StateReader;
class StateWriter;

class CasioCompanionUsbFunction final : public UsbDevicePort {
public:
    using PullUpFn = std::function<bool()>;
    using ChangeFn = std::function<void()>;

    static constexpr uint32_t kDescriptorWords = 0x48u;
    static constexpr uint32_t kSetupBytes      = UsbDevicePort::kSetupBytes;
    static constexpr uint32_t kFifoBytes       = 64u;

    void Init(PullUpFn pull_up, ChangeFn status_changed);
    void PowerOn();

    void SetDescriptor(uint32_t index, uint32_t value) { descriptors_[index] = value; }

    uint32_t IntStat(uint32_t index) const;
    void     ClearIntStat(uint32_t index, uint32_t keep);
    uint32_t PortStatus() const;
    uint32_t ConfigStatus() const;
    uint32_t Configuration() const { return responder_.ConfigurationValue(); }
    bool     Ep2Ready() const { return ep2_.ready; }
    bool     Ep1Free() const { return !ep1_.ready && ep1_.data.empty(); }

    uint8_t  ReadSetupByte();
    uint32_t Ep2Count() const;
    uint8_t  ReadEp2Byte();
    uint32_t TakeEp2(uint8_t* dst, uint32_t max);
    void     FillEp1(const uint8_t* src, uint32_t len);
    bool     WriteEp3(uint8_t value);
    void     ClearFifos(uint32_t bits);
    void     Validate(uint32_t bits);
    void     StallEp0();
    void     SetEp1Off();
    void     CoreReset();

    bool         PullUp() const override;
    bool         HighSpeed() const override { return false; }
    void         BusReset() override;
    void         Suspend() override {}
    UsbHandshake Setup(uint32_t ep, const uint8_t (&setup)[kSetupBytes]) override;
    UsbHandshake In(uint32_t ep, uint8_t* dst, uint32_t max, uint32_t& got) override;
    UsbHandshake Out(uint32_t ep, const uint8_t* src, uint32_t len) override;
    uint32_t     MaxPacket(uint32_t ep, bool in) const override;
    void         AddChangeListener(std::function<void()> fn) override { listeners_.Add(std::move(fn)); }
    void         PullUpChanged() { listeners_.Call(); }

    void SaveState(StateWriter& w);
    void RestoreState(StateReader& r);

private:
    class Responder final : public UsbDevice {
    public:
        explicit Responder(const CasioCompanionUsbFunction& owner) : owner_(owner) {}
        bool GetDescriptor(uint8_t type, uint8_t index, uint16_t lang_id, std::vector<uint8_t>& out) override;
        bool HighSpeed() const override { return false; }

    private:
        const CasioCompanionUsbFunction& owner_;
    };

    struct Fifo {
        std::vector<uint8_t> data;
        uint32_t             read  = 0u;
        bool                 ready = false;
    };

    enum class Control : uint8_t { kIdle, kStandardIn, kStandardStatus, kClassStatus };

    void                 ResetEndpoints();
    std::vector<uint8_t> DescriptorBytes(uint32_t first_word, uint32_t count) const;
    UsbHandshake         SetupStandard(const UsbDevice::SetupPacket& packet);
    UsbHandshake         InEp0(uint8_t* dst, uint32_t max, uint32_t& got);
    UsbHandshake         InEp1(uint8_t* dst, uint32_t max, uint32_t& got);
    UsbHandshake         InEp3(uint8_t* dst, uint32_t max, uint32_t& got);
    void                 Raise(uint32_t index, uint32_t bits);
    void                 Changed();

    PullUpFn                               pull_up_;
    ChangeFn                               status_changed_;
    Responder                              responder_{*this};
    CallbackList<>                         listeners_;
    std::array<uint32_t, kDescriptorWords> descriptors_{};
    std::array<uint32_t, 3>                latched_{};
    std::array<uint8_t, kSetupBytes>       setup_{};
    uint32_t                               setup_read_ = kSetupBytes;
    Control                                control_    = Control::kIdle;
    bool                                   ep0_stall_  = false;
    bool                                   status_go_  = false;
    bool                                   ep1_off_    = false;
    Fifo                                   ep1_;
    Fifo                                   ep2_;
    Fifo                                   ep3_;
};

}
