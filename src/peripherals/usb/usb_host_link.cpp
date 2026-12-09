#include "usb_host_link.h"

#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/log.h>
#include <cerfcore/state/state_stream.h>
#include "../../core/deferred_jobs.h"

#include <algorithm>
#include <utility>

namespace cerfcore {

namespace {

using Request = UsbDevice::SetupPacket;

constexpr int64_t  kAttachDebounceNs  = 100'000'000;
constexpr int64_t  kResetRecoveryNs   = 10'000'000;
constexpr int64_t  kRequestTimeoutNs  = 5'000'000'000;
constexpr int64_t  kSuspendIdleNs     = 3'000'000;
constexpr uint32_t kEnumerationTries  = 4u;
constexpr uint16_t kAddress           = 1u;
constexpr uint8_t  kPortRequestType   = UsbDevice::kReqTypeClass | UsbDevice::kReqRecipOther;
constexpr uint16_t kPortFeatureReset  = 4u;
constexpr uint32_t kInKeyShift        = 16u;
constexpr uint32_t kInterfaceCount    = 256u;
constexpr uint16_t kDescriptorTypeShift = 8u;

UsbTransfer ControlRequest(uint8_t type, uint8_t request, uint16_t value, uint16_t index, uint16_t length) {
    UsbTransfer t;
    t.control = true;
    Request{type, request, value, index, length}.Encode(t.setup);
    t.data.assign(length, 0u);
    return t;
}

UsbTransfer GetDescriptor(uint8_t type, uint16_t length) {
    return ControlRequest(UsbDevice::kReqDirDeviceToHost, UsbDevice::kReqGetDescriptor,
                          static_cast<uint16_t>(type << kDescriptorTypeShift), 0u, length);
}

uint32_t EndpointKey(const UsbTransfer& t) { return 1u << (t.ep + (t.in && !t.control ? kInKeyShift : 0u)); }

std::vector<uint8_t> Received(const UsbTransfer& t) {
    return std::vector<uint8_t>(t.data.begin(), t.data.begin() + t.actual);
}

bool ConfigurationValid(const std::vector<uint8_t>& config) {
    if (config.size() < UsbDevice::kCfgDescSize) return false;
    const uint8_t length = config[UsbDevice::kDescOffLength];
    return config[UsbDevice::kDescOffType] == UsbDevice::kDescConfiguration && length >= UsbDevice::kCfgDescSize &&
           length <= config.size();
}

}

UsbHostLink::UsbHostLink(CerfEmulator& emu, UsbDevicePort& port, UsbHostLinkClient& client)
    : emu_(emu), port_(port), client_(client), transfers_(port) {}

void UsbHostLink::Attach() {
    jobs_     = &emu_.Get<DeferredJobs>();
    clock_    = &emu_.Get<GuestCycleClock>();
    attach_   = clock_->Add([this] {
        if (step_ == Step::kAttach) StartReset();
    });
    recovery_ = clock_->Add([this] {
        if (step_ == Step::kRecovery) step_ = Step::kDevice;
        Run();
    });
    timeout_ = clock_->Add([this] {
        if (!internal_open_) return;
        internal_open_ = false;
        FailEnumeration("a request timed out", UsbTransferStatus::kNoResponse);
        Run();
    });
    idle_ = clock_->Add([this] {
        if (bus_idle_) port_.Suspend();
    });
    port_.AddChangeListener([this] { Run(); });
}

void UsbHostLink::Connect() {
    connected_ = true;
    open_      = false;
    Run();
}

void UsbHostLink::Disconnect(bool open) {
    connected_ = false;
    open_      = open;
    bus_idle_  = false;
    Run();
}

void UsbHostLink::Resume() {
    jobs_->PostToGuestThread([this] {
        if (step_ == Step::kAttach) clock_->Arm(attach_, clock_->CycleAfterNs(kAttachDebounceNs));
        if (step_ == Step::kRecovery) clock_->Arm(recovery_, clock_->CycleAfterNs(kResetRecoveryNs));
        if (internal_open_) clock_->Arm(timeout_, clock_->CycleAfterNs(kRequestTimeoutNs));
        Run();
    });
}

void UsbHostLink::Run() {
    if (running_) {
        rerun_ = true;
        return;
    }
    running_ = true;
    do {
        rerun_ = false;
        RunOnce();
        std::vector<Done> done;
        done.swap(done_);
        for (Done& d : done) client_.TransferDone(d.transfer, d.status);
    } while (rerun_);
    running_ = false;
}

void UsbHostLink::RunOnce() {
    const bool device_pulled = port_.PullUp();
    const bool idle          = open_ && device_pulled;
    if (idle != bus_idle_) {
        bus_idle_ = idle;
        if (idle) clock_->Arm(idle_, clock_->CycleAfterNs(kSuspendIdleNs));
        else      clock_->Disarm(idle_);
    }
    const bool pulled = connected_ && device_pulled;
    if (pulled != pulled_up_) {
        pulled_up_ = pulled;
        LOG(UsbOtg, "[USBHOST] device %s\n", pulled ? "attached" : "detached");
        if (pulled) {
            configuration_ = 0u;
            alternates_.fill(0u);
            attempt_       = 0u;
            BeginAttach();
        } else {
            Lose();
        }
    }
    if (step_ != Step::kReady && !Enumerate()) return;
    RunPending();
}

void UsbHostLink::BeginAttach() {
    clock_->Disarm(timeout_);
    internal_open_ = false;
    step_          = Step::kAttach;
    clock_->Arm(attach_, clock_->CycleAfterNs(kAttachDebounceNs));
}

void UsbHostLink::StartReset() {
    port_.BusReset();
    clock_->Disarm(timeout_);
    internal_open_ = false;
    step_          = Step::kRecovery;
    clock_->Arm(recovery_, clock_->CycleAfterNs(kResetRecoveryNs));
}

void UsbHostLink::Lose() {
    clock_->Disarm(attach_);
    clock_->Disarm(recovery_);
    clock_->Disarm(timeout_);
    attempt_       = 0u;
    step_          = Step::kIdle;
    internal_open_ = false;
    restoring_     = false;
    configuration_ = 0u;
    alternates_.fill(0u);
    pending_.clear();
    if (resetting_) {
        resetting_ = false;
        done_.push_back(Done{std::move(reset_), UsbTransferStatus::kNoResponse});
    }
    client_.LinkLost();
}

bool UsbHostLink::Enumerate() {
    while (step_ >= Step::kDevice && step_ < Step::kReady) {
        if (!internal_open_) {
            if (!BuildStep()) continue;
            internal_open_ = true;
            clock_->Arm(timeout_, clock_->CycleAfterNs(kRequestTimeoutNs));
        }
        const UsbTransferStatus status = transfers_.Advance(internal_);
        if (status == UsbTransferStatus::kPending) return false;
        clock_->Disarm(timeout_);
        internal_open_ = false;
        if (status != UsbTransferStatus::kDone) {
            FailEnumeration("a request failed", status);
            return false;
        }
        if (!FinishStep()) break;
    }
    return step_ == Step::kReady;
}

bool UsbHostLink::BuildStep() {
    switch (step_) {
    case Step::kDevice:
        internal_ = GetDescriptor(UsbDevice::kDescDevice, UsbDevice::kDevDescSize);
        return true;
    case Step::kAddress:
        internal_ = ControlRequest(0u, UsbDevice::kReqSetAddress, kAddress, 0u, 0u);
        return true;
    case Step::kConfigHead:
        internal_ = GetDescriptor(UsbDevice::kDescConfiguration, UsbDevice::kCfgDescSize);
        return true;
    case Step::kConfigFull:
        internal_ = GetDescriptor(
            UsbDevice::kDescConfiguration,
            std::max<uint16_t>(cerf::le::U16(enumeration_.configuration.data(), UsbDevice::kCfgDescOffTotalLength),
                               UsbDevice::kCfgDescSize));
        return true;
    case Step::kConfigure:
        if (configuration_ == 0u) {
            step_      = Step::kInterfaces;
            interface_ = 0u;
            return false;
        }
        internal_ = ControlRequest(0u, UsbDevice::kReqSetConfiguration, configuration_, 0u, 0u);
        return true;
    case Step::kInterfaces:
        while (interface_ < kInterfaceCount && alternates_[interface_] == 0u) ++interface_;
        if (interface_ == kInterfaceCount) {
            Ready();
            return false;
        }
        internal_ = ControlRequest(UsbDevice::kReqRecipInterface, UsbDevice::kReqSetInterface, alternates_[interface_],
                                   static_cast<uint16_t>(interface_), 0u);
        return true;
    default:
        return false;
    }
}

bool UsbHostLink::FinishStep() {
    switch (step_) {
    case Step::kDevice:
        enumeration_.device = Received(internal_);
        if (enumeration_.device.size() < UsbDevice::kDevDescSize) {
            FailEnumeration("the device descriptor is short", UsbTransferStatus::kNoResponse);
            return false;
        }
        step_ = Step::kAddress;
        return true;
    case Step::kAddress:
        step_ = Step::kConfigHead;
        return true;
    case Step::kConfigHead:
        enumeration_.configuration = Received(internal_);
        if (enumeration_.configuration.size() < UsbDevice::kCfgDescOffTotalLength + sizeof(uint16_t)) {
            FailEnumeration("the configuration descriptor is short", UsbTransferStatus::kNoResponse);
            return false;
        }
        step_ = Step::kConfigFull;
        return true;
    case Step::kConfigFull:
        if (internal_.actual < internal_.data.size()) {
            LOG(UsbOtg, "[USBHOST] configuration descriptor is short: total length %zu, returned %u\n",
                internal_.data.size(), internal_.actual);
        }
        enumeration_.configuration = Received(internal_);
        if (!ConfigurationValid(enumeration_.configuration)) {
            FailEnumeration("the configuration descriptor is invalid", UsbTransferStatus::kNoResponse);
            return false;
        }
        enumeration_.high_speed = port_.HighSpeed();
        if (!restoring_) {
            Ready();
            return false;
        }
        step_ = Step::kConfigure;
        return true;
    case Step::kConfigure:
        step_      = Step::kInterfaces;
        interface_ = 0u;
        return true;
    case Step::kInterfaces:
        ++interface_;
        return true;
    default:
        return false;
    }
}

void UsbHostLink::Ready() {
    step_      = Step::kReady;
    restoring_ = false;
    LOG(UsbOtg, "[USBHOST] device 0x%04X:0x%04X enumerated, %zu-byte configuration\n",
        cerf::le::U16(enumeration_.device.data(), UsbDevice::kDevDescOffIdVendor),
        cerf::le::U16(enumeration_.device.data(), UsbDevice::kDevDescOffIdProduct), enumeration_.configuration.size());
    client_.LinkEnumerated(enumeration_);
    if (!resetting_) return;
    resetting_ = false;
    done_.push_back(Done{std::move(reset_), UsbTransferStatus::kDone});
}

void UsbHostLink::FailEnumeration(const char* what, UsbTransferStatus status) {
    LOG(UsbOtg, "[USBHOST] enumeration attempt %u step %u stopped: %s\n", attempt_ + 1u, static_cast<unsigned>(step_),
        what);
    if (++attempt_ < kEnumerationTries) {
        StartReset();
        return;
    }
    attempt_   = 0u;
    step_      = Step::kIdle;
    restoring_ = false;
    if (!resetting_) return;
    resetting_ = false;
    done_.push_back(Done{std::move(reset_), status});
}

void UsbHostLink::Submit(UsbTransfer transfer) {
    if (transfer.control) {
        const Request request = Request::Decode(transfer.setup);
        if (request.bmRequestType == 0u && request.bRequest == UsbDevice::kReqSetAddress) {
            done_.push_back(Done{std::move(transfer), UsbTransferStatus::kDone});
            Run();
            return;
        }
        if (request.bmRequestType == kPortRequestType && request.bRequest == UsbDevice::kReqSetFeature &&
            request.wValue == kPortFeatureReset) {
            BeginReset();
            if (pulled_up_) {
                resetting_ = true;
                reset_     = std::move(transfer);
            } else {
                done_.push_back(Done{std::move(transfer), UsbTransferStatus::kNoResponse});
            }
            Run();
            return;
        }
    }
    pending_.push_back(std::move(transfer));
    Run();
}

void UsbHostLink::ResetDevice() {
    BeginReset();
    Run();
}

void UsbHostLink::BeginReset() {
    for (UsbTransfer& t : pending_) done_.push_back(Done{std::move(t), UsbTransferStatus::kNoResponse});
    pending_.clear();
    if (resetting_) done_.push_back(Done{std::move(reset_), UsbTransferStatus::kNoResponse});
    resetting_ = false;
    if (!pulled_up_) return;
    restoring_ = true;
    attempt_   = 0u;
    StartReset();
}

bool UsbHostLink::Unlink(uint32_t tag) {
    if (resetting_ && reset_.tag == tag) {
        resetting_ = false;
        reset_     = UsbTransfer{};
        return true;
    }
    for (auto it = pending_.begin(); it != pending_.end(); ++it) {
        if (it->tag != tag) continue;
        pending_.erase(it);
        return true;
    }
    return false;
}

std::optional<uint8_t> UsbHostLink::EndpointType(uint32_t ep, bool in) const {
    if (ep == 0u) return UsbDevice::kEpAttrControl;
    if (step_ != Step::kReady || configuration_ == 0u) return std::nullopt;
    std::optional<uint8_t> type;
    bool                   active = false;
    UsbDevice::ForEachDescriptor(enumeration_.configuration, [&](const uint8_t* d, uint32_t length) {
        if (d[UsbDevice::kDescOffType] == UsbDevice::kDescInterface && length >= UsbDevice::kIfDescSize) {
            active = d[UsbDevice::kIfDescOffAlternate] == alternates_[d[UsbDevice::kIfDescOffNumber]];
            return;
        }
        if (!active || d[UsbDevice::kDescOffType] != UsbDevice::kDescEndpoint || length < UsbDevice::kEpDescSize) return;
        const uint8_t address = d[UsbDevice::kEpDescOffAddress];
        const uint8_t kind = static_cast<uint8_t>(d[UsbDevice::kEpDescOffAttributes] & UsbDevice::kEpAttrTransferTypeMask);
        if (static_cast<uint32_t>(address & UsbDevice::kEpAddressNumberMask) != ep) return;
        if (kind != UsbDevice::kEpAttrControl && ((address & UsbDevice::kEpAddressIn) != 0u) != in) return;
        type = kind;
    });
    return type;
}

void UsbHostLink::Track(const UsbTransfer& transfer) {
    const Request request = Request::Decode(transfer.setup);
    if (request.bmRequestType == 0u && request.bRequest == UsbDevice::kReqSetConfiguration) {
        configuration_ = static_cast<uint8_t>(request.wValue);
        alternates_.fill(0u);
    }
    if (request.bmRequestType == UsbDevice::kReqRecipInterface && request.bRequest == UsbDevice::kReqSetInterface) {
        alternates_[static_cast<uint8_t>(request.wIndex)] = static_cast<uint8_t>(request.wValue);
    }
}

void UsbHostLink::RunPending() {
    uint32_t busy = 0u;
    for (auto it = pending_.begin(); it != pending_.end();) {
        const uint32_t key = EndpointKey(*it);
        if ((busy & key) != 0u) {
            ++it;
            continue;
        }
        const UsbTransferStatus status = transfers_.Advance(*it);
        if (status == UsbTransferStatus::kPending) {
            busy |= key;
            ++it;
            continue;
        }
        if (status == UsbTransferStatus::kDone && it->control) Track(*it);
        done_.push_back(Done{std::move(*it), status});
        it = pending_.erase(it);
    }
}

void UsbHostLink::SaveState(StateWriter& w) {
    w.Write<uint8_t>("usblink_connected", connected_ ? 1u : 0u);
    w.Write<uint8_t>("usblink_pulled_up", pulled_up_ ? 1u : 0u);
    w.Write<uint8_t>("usblink_step", static_cast<uint8_t>(step_));
    w.Write<uint8_t>("usblink_internal_open", internal_open_ ? 1u : 0u);
    w.Write("usblink_attempt", attempt_);
    internal_.SaveState(w);
    w.Write("usblink_interface", interface_);
    w.Write<uint8_t>("usblink_restoring", restoring_ ? 1u : 0u);
    w.Write<uint8_t>("usblink_resetting", resetting_ ? 1u : 0u);
    reset_.SaveState(w);
    w.Write("usblink_configuration", configuration_);
    w.WriteBytes("usblink_alternates", alternates_.data(), alternates_.size());
    const uint32_t device = static_cast<uint32_t>(enumeration_.device.size());
    w.Write("usblink_device_bytes", device);
    if (device != 0u) w.WriteBytes("usblink_device", enumeration_.device.data(), device);
    const uint32_t config = static_cast<uint32_t>(enumeration_.configuration.size());
    w.Write("usblink_config_bytes", config);
    if (config != 0u) w.WriteBytes("usblink_config", enumeration_.configuration.data(), config);
    w.Write<uint8_t>("usblink_high_speed", enumeration_.high_speed ? 1u : 0u);
    w.Write("usblink_pending", static_cast<uint32_t>(pending_.size()));
    for (const UsbTransfer& t : pending_) t.SaveState(w);
}

void UsbHostLink::RestoreState(StateReader& r) {
    uint8_t flag = 0u;
    r.Read("usblink_connected", flag);
    connected_ = flag != 0u;
    r.Read("usblink_pulled_up", flag);
    pulled_up_ = flag != 0u;
    uint8_t step = 0u;
    r.Read("usblink_step", step);
    step_ = static_cast<Step>(step);
    r.Read("usblink_internal_open", flag);
    internal_open_ = flag != 0u;
    r.Read("usblink_attempt", attempt_);
    internal_.RestoreState(r);
    r.Read("usblink_interface", interface_);
    r.Read("usblink_restoring", flag);
    restoring_ = flag != 0u;
    r.Read("usblink_resetting", flag);
    resetting_ = flag != 0u;
    reset_.RestoreState(r);
    r.Read("usblink_configuration", configuration_);
    r.ReadBytes("usblink_alternates", alternates_.data(), alternates_.size());
    uint32_t bytes = 0u;
    r.Read("usblink_device_bytes", bytes);
    enumeration_.device.assign(bytes, 0u);
    if (bytes != 0u) r.ReadBytes("usblink_device", enumeration_.device.data(), bytes);
    r.Read("usblink_config_bytes", bytes);
    enumeration_.configuration.assign(bytes, 0u);
    if (bytes != 0u) r.ReadBytes("usblink_config", enumeration_.configuration.data(), bytes);
    r.Read("usblink_high_speed", flag);
    enumeration_.high_speed = flag != 0u;
    uint32_t pending = 0u;
    r.Read("usblink_pending", pending);
    pending_.assign(pending, UsbTransfer{});
    for (UsbTransfer& t : pending_) t.RestoreState(r);
    clock_->Disarm(recovery_);
    clock_->Disarm(timeout_);
    clock_->Disarm(idle_);
    open_     = false;
    bus_idle_ = false;
}

}
