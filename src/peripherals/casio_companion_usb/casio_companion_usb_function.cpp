#include "casio_companion_usb_function.h"

#include <cerfcore/state/state_stream.h>
#include "../usb/usb_state.h"

#include <algorithm>
#include <cstring>

namespace cerfcore {

namespace {

constexpr uint32_t kDeviceWord           = 15u;
constexpr uint32_t kConfigWord           = 33u;
constexpr uint32_t kInt0Ep1Empty         = 0x04u;
constexpr uint32_t kInt1SetupData        = 0x01u;
constexpr uint32_t kInt1Ep2Data          = 0x04u;
constexpr uint32_t kInt1Setup            = 0x10u;
constexpr uint32_t kInt1StatusIn         = 0x20u;
constexpr uint32_t kInt2Config           = 0x04u;
constexpr uint32_t kInt2StatusDone       = 0x08u;
constexpr uint32_t kPortEp2Data          = 0x08u;
constexpr uint32_t kPortEp3Busy          = 0x10u;
constexpr uint32_t kConfigured           = 0x80u;
constexpr uint32_t kClearEp0Setup        = 0x01u;
constexpr uint32_t kClearEp1             = 0x04u;
constexpr uint32_t kClearEp2             = 0x08u;
constexpr uint32_t kClearEp3             = 0x10u;
constexpr uint32_t kValidateEp0          = 0x01u;
constexpr uint32_t kValidateEp1          = 0x02u;
constexpr uint32_t kValidateEp3          = 0x04u;
constexpr uint32_t kEp0                  = 0u;
constexpr uint32_t kEp1                  = 1u;
constexpr uint32_t kEp2                  = 2u;
constexpr uint32_t kEp3                  = 3u;
constexpr uint32_t kDeviceMaxPacket0Byte = 7u;

void ClearFifo(std::vector<uint8_t>& data, uint32_t& read, bool& ready) {
    data.clear();
    read  = 0u;
    ready = false;
}

}

bool CasioCompanionUsbFunction::Responder::GetDescriptor(uint8_t type, uint8_t index, uint16_t, std::vector<uint8_t>& out) {
    if (index != 0u) return false;
    if (type == kDescDevice) {
        out = owner_.DescriptorBytes(kDeviceWord, kDevDescSize);
        return true;
    }
    if (type != kDescConfiguration) return false;
    const std::vector<uint8_t> head = owner_.DescriptorBytes(kConfigWord, kCfgDescSize);
    const uint32_t total = head[kCfgDescOffTotalLength] | (static_cast<uint32_t>(head[kCfgDescOffTotalLength + 1u]) << 8);
    out = owner_.DescriptorBytes(kConfigWord, std::min(total, kDescriptorWords - kConfigWord));
    return true;
}

std::vector<uint8_t> CasioCompanionUsbFunction::DescriptorBytes(uint32_t first_word, uint32_t count) const {
    std::vector<uint8_t> bytes(count);
    for (uint32_t i = 0; i < count; ++i) bytes[i] = static_cast<uint8_t>(descriptors_[first_word + i]);
    return bytes;
}

void CasioCompanionUsbFunction::Init(PullUpFn pull_up, ChangeFn status_changed) {
    pull_up_        = std::move(pull_up);
    status_changed_ = std::move(status_changed);
}

void CasioCompanionUsbFunction::PowerOn() {
    descriptors_.fill(0u);
    ep1_off_ = false;
    ResetEndpoints();
}

void CasioCompanionUsbFunction::CoreReset() {
    ep1_off_ = false;
    ResetEndpoints();
    Changed();
}

void CasioCompanionUsbFunction::Changed() {
    status_changed_();
    listeners_.Call();
}

void CasioCompanionUsbFunction::ResetEndpoints() {
    responder_.ResetToDefault();
    latched_.fill(0u);
    setup_read_ = kSetupBytes;
    control_    = Control::kIdle;
    ep0_stall_  = false;
    status_go_  = false;
    ClearFifo(ep1_.data, ep1_.read, ep1_.ready);
    ClearFifo(ep2_.data, ep2_.read, ep2_.ready);
    ClearFifo(ep3_.data, ep3_.read, ep3_.ready);
}

uint32_t CasioCompanionUsbFunction::IntStat(uint32_t index) const {
    uint32_t level = 0u;
    if (index == 0u && !ep1_off_ && Ep1Free()) level |= kInt0Ep1Empty;
    if (index == 1u) {
        if (setup_read_ < kSetupBytes) level |= kInt1SetupData;
        if (ep2_.ready) level |= kInt1Ep2Data;
    }
    return latched_[index] | level;
}

void CasioCompanionUsbFunction::ClearIntStat(uint32_t index, uint32_t keep) {
    latched_[index] &= keep;
    Changed();
}

uint32_t CasioCompanionUsbFunction::PortStatus() const {
    return (ep2_.ready ? kPortEp2Data : 0u) | (ep3_.ready ? kPortEp3Busy : 0u);
}

uint32_t CasioCompanionUsbFunction::ConfigStatus() const {
    return responder_.ConfigurationValue() != 0u ? kConfigured : 0u;
}

uint8_t CasioCompanionUsbFunction::ReadSetupByte() {
    if (setup_read_ >= kSetupBytes) return 0u;
    const uint8_t value = setup_[setup_read_++];
    if (setup_read_ == kSetupBytes) Changed();
    return value;
}

uint32_t CasioCompanionUsbFunction::Ep2Count() const {
    return ep2_.ready ? static_cast<uint32_t>(ep2_.data.size()) - ep2_.read : 0u;
}

uint8_t CasioCompanionUsbFunction::ReadEp2Byte() {
    uint8_t value = 0u;
    TakeEp2(&value, 1u);
    return value;
}

uint32_t CasioCompanionUsbFunction::TakeEp2(uint8_t* dst, uint32_t max) {
    const uint32_t count = std::min(max, Ep2Count());
    if (count != 0u) std::memcpy(dst, ep2_.data.data() + ep2_.read, count);
    ep2_.read += count;
    if (ep2_.ready && ep2_.read == ep2_.data.size()) {
        ClearFifo(ep2_.data, ep2_.read, ep2_.ready);
        Changed();
    }
    return count;
}

void CasioCompanionUsbFunction::FillEp1(const uint8_t* src, uint32_t len) {
    ep1_.data.assign(src, src + len);
    if (len == kFifoBytes) ep1_.ready = true;
    Changed();
}

bool CasioCompanionUsbFunction::WriteEp3(uint8_t value) {
    if (ep3_.ready || ep3_.data.size() >= MaxPacket(kEp3, true)) return false;
    ep3_.data.push_back(value);
    return true;
}

void CasioCompanionUsbFunction::ClearFifos(uint32_t bits) {
    if (bits & kClearEp0Setup) setup_read_ = kSetupBytes;
    if (bits & kClearEp1) ClearFifo(ep1_.data, ep1_.read, ep1_.ready);
    if (bits & kClearEp2) ClearFifo(ep2_.data, ep2_.read, ep2_.ready);
    if (bits & kClearEp3) ClearFifo(ep3_.data, ep3_.read, ep3_.ready);
    Changed();
}

void CasioCompanionUsbFunction::Validate(uint32_t bits) {
    if (bits & kValidateEp0) status_go_ = true;
    if (bits & kValidateEp1) ep1_.ready = true;
    if (bits & kValidateEp3) ep3_.ready = true;
    Changed();
}

void CasioCompanionUsbFunction::StallEp0() {
    ep0_stall_ = true;
    Changed();
}

void CasioCompanionUsbFunction::SetEp1Off() {
    ep1_off_ = true;
    Changed();
}

void CasioCompanionUsbFunction::Raise(uint32_t index, uint32_t bits) {
    latched_[index] |= bits;
    Changed();
}

bool CasioCompanionUsbFunction::PullUp() const { return pull_up_(); }

void CasioCompanionUsbFunction::BusReset() {
    ResetEndpoints();
    Changed();
}

UsbHandshake CasioCompanionUsbFunction::SetupStandard(const UsbDevice::SetupPacket& packet) {
    const uint8_t before = responder_.ConfigurationValue();
    if (!responder_.BeginControlTransfer(packet)) {
        ep0_stall_ = true;
        return UsbHandshake::kAck;
    }
    if (before != responder_.ConfigurationValue()) Raise(2u, kInt2Config);
    control_ = (packet.bmRequestType & UsbDevice::kReqDirDeviceToHost) != 0u ? Control::kStandardIn
                                                                            : Control::kStandardStatus;
    return UsbHandshake::kAck;
}

UsbHandshake CasioCompanionUsbFunction::Setup(uint32_t ep, const uint8_t (&setup)[kSetupBytes]) {
    if (ep != kEp0) return UsbHandshake::kNoResponse;
    const UsbDevice::SetupPacket packet = UsbDevice::SetupPacket::Decode(setup);
    ep0_stall_ = false;
    status_go_ = false;
    responder_.FinishControlTransfer();
    if ((packet.bmRequestType & UsbDevice::kReqTypeMask) == UsbDevice::kReqTypeStandard) return SetupStandard(packet);
    std::memcpy(setup_.data(), setup, kSetupBytes);
    setup_read_ = 0u;
    control_    = Control::kClassStatus;
    Raise(1u, kInt1Setup);
    return UsbHandshake::kAck;
}

UsbHandshake CasioCompanionUsbFunction::InEp0(uint8_t* dst, uint32_t max, uint32_t& got) {
    if (ep0_stall_) return UsbHandshake::kStall;
    switch (control_) {
        case Control::kStandardIn:
            got = responder_.ReadControlReply(dst, std::min(max, MaxPacket(kEp0, true)));
            return UsbHandshake::kAck;
        case Control::kStandardStatus:
            control_ = Control::kIdle;
            return UsbHandshake::kAck;
        case Control::kClassStatus:
            if (!status_go_) {
                if ((latched_[1] & kInt1StatusIn) == 0u) Raise(1u, kInt1StatusIn);
                return UsbHandshake::kNak;
            }
            control_   = Control::kIdle;
            status_go_ = false;
            Raise(2u, kInt2StatusDone);
            return UsbHandshake::kAck;
        case Control::kIdle: return UsbHandshake::kStall;
    }
    return UsbHandshake::kStall;
}

UsbHandshake CasioCompanionUsbFunction::InEp1(uint8_t* dst, uint32_t max, uint32_t& got) {
    if (ep1_off_ || !ep1_.ready) return UsbHandshake::kNak;
    got = std::min(max, static_cast<uint32_t>(ep1_.data.size()));
    if (got != 0u) std::memcpy(dst, ep1_.data.data(), got);
    ClearFifo(ep1_.data, ep1_.read, ep1_.ready);
    Changed();
    return UsbHandshake::kAck;
}

UsbHandshake CasioCompanionUsbFunction::InEp3(uint8_t* dst, uint32_t max, uint32_t& got) {
    if (!ep3_.ready) return UsbHandshake::kNak;
    got = std::min(max, static_cast<uint32_t>(ep3_.data.size()));
    if (got != 0u) std::memcpy(dst, ep3_.data.data(), got);
    ClearFifo(ep3_.data, ep3_.read, ep3_.ready);
    Changed();
    return UsbHandshake::kAck;
}

UsbHandshake CasioCompanionUsbFunction::In(uint32_t ep, uint8_t* dst, uint32_t max, uint32_t& got) {
    got = 0u;
    switch (ep) {
        case kEp0: return InEp0(dst, max, got);
        case kEp1: return InEp1(dst, max, got);
        case kEp3: return InEp3(dst, max, got);
        default:   return UsbHandshake::kNoResponse;
    }
}

UsbHandshake CasioCompanionUsbFunction::Out(uint32_t ep, const uint8_t* src, uint32_t len) {
    if (ep == kEp0) {
        if (ep0_stall_) return UsbHandshake::kStall;
        if (control_ == Control::kStandardIn) {
            responder_.FinishControlTransfer();
            control_ = Control::kIdle;
            return UsbHandshake::kAck;
        }
        return control_ == Control::kClassStatus ? UsbHandshake::kNak : UsbHandshake::kStall;
    }
    if (ep != kEp2) return UsbHandshake::kNoResponse;
    if (ep2_.ready) return UsbHandshake::kNak;
    if (len == 0u) return UsbHandshake::kAck;
    ep2_.data.assign(src, src + len);
    ep2_.read  = 0u;
    ep2_.ready = true;
    Changed();
    return UsbHandshake::kAck;
}

uint32_t CasioCompanionUsbFunction::MaxPacket(uint32_t ep, bool in) const {
    if (ep == kEp0) return descriptors_[kDeviceWord + kDeviceMaxPacket0Byte] & 0xFFu;
    std::vector<uint8_t> config;
    Responder probe(*this);
    probe.GetDescriptor(UsbDevice::kDescConfiguration, 0u, 0u, config);
    uint32_t found = 0u;
    UsbDevice::ForEachDescriptor(config, [&](const uint8_t* d, uint32_t length) {
        if (length < UsbDevice::kEpDescSize || d[UsbDevice::kDescOffType] != UsbDevice::kDescEndpoint) return;
        const uint8_t address = d[UsbDevice::kEpDescOffAddress];
        const bool    is_in   = (address & UsbDevice::kEpAddressIn) != 0u;
        if (static_cast<uint32_t>(address & UsbDevice::kEpAddressNumberMask) != ep || is_in != in) return;
        found = (d[UsbDevice::kEpDescOffMaxPacket] | (static_cast<uint32_t>(d[UsbDevice::kEpDescOffMaxPacket + 1u]) << 8)) &
                UsbDevice::kEpMaxPacketMask;
    });
    return found;
}

void CasioCompanionUsbFunction::SaveState(StateWriter& w) {
    for (uint32_t d : descriptors_) w.Write("usb_descriptor", d);
    for (uint32_t l : latched_) w.Write("usb_int_latched", l);
    w.WriteBytes("usb_setup", setup_.data(), kSetupBytes);
    w.Write("usb_setup_read", setup_read_);
    w.Write<uint8_t>("usb_control", static_cast<uint8_t>(control_));
    w.Write<uint8_t>("usb_ep0_stall", ep0_stall_ ? 1u : 0u);
    w.Write<uint8_t>("usb_status_go", status_go_ ? 1u : 0u);
    w.Write<uint8_t>("usb_ep1_off", ep1_off_ ? 1u : 0u);
    for (Fifo* fifo : {&ep1_, &ep2_, &ep3_}) {
        UsbState::WriteBuffer(w, "usb_fifo_size", "usb_fifo", fifo->data);
        w.Write("usb_fifo_read", fifo->read);
        w.Write<uint8_t>("usb_fifo_ready", fifo->ready ? 1u : 0u);
    }
    responder_.SaveState(w);
}

void CasioCompanionUsbFunction::RestoreState(StateReader& r) {
    uint8_t control = 0u, stall = 0u, go = 0u, off = 0u;
    for (uint32_t& d : descriptors_) r.Read("usb_descriptor", d);
    for (uint32_t& l : latched_) r.Read("usb_int_latched", l);
    r.ReadBytes("usb_setup", setup_.data(), kSetupBytes);
    r.Read("usb_setup_read", setup_read_);
    r.Read("usb_control", control);
    r.Read("usb_ep0_stall", stall);
    r.Read("usb_status_go", go);
    r.Read("usb_ep1_off", off);
    for (Fifo* fifo : {&ep1_, &ep2_, &ep3_}) {
        uint8_t ready = 0u;
        UsbState::ReadBuffer(r, "usb_fifo_size", "usb_fifo", fifo->data, kFifoBytes);
        r.Read("usb_fifo_read", fifo->read);
        r.Read("usb_fifo_ready", ready);
        fifo->ready = ready != 0u;
    }
    responder_.RestoreState(r);
    control_   = static_cast<Control>(control);
    ep0_stall_ = stall != 0u;
    status_go_ = go != 0u;
    ep1_off_   = off != 0u;
}

}
