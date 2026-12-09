#include "usb_connector.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/machine_requests.h>
#include <cerfcore/state/emulation_freeze.h>
#include <cerfcore/state/state_stream.h>
#include "../../core/deferred_jobs.h"
#include "ford_sync_gen2_usb_flasher.h"
#include "usb_wall_charger.h"
#include "usbip_host.h"

#include <utility>

namespace cerfcore {

UsbConnector::UsbConnector(CerfEmulator& emu, ObjectIdentity identity, DevicePort device)
    : emu_(emu), identity_(std::move(identity)), device_(std::move(device)),
      types_{UsbIpHost::Type(emu), UsbWallCharger::Type(), FordSyncGen2UsbFlasher::Type(emu)},
      gap_(emu, [this] { GapClosed(); }) {}

UsbHostLink& UsbConnector::Link() {
    std::call_once(link_once_, [this] {
        link_ = std::make_unique<UsbHostLink>(emu_, device_(), static_cast<UsbHostLinkClient&>(*this));
        link_->Attach();
    });
    return *link_;
}

void UsbConnector::Attach() {
    Link();
    emu_.Get<DeferredJobs>().PostToGuestThread([this] { ApplyCable(); });
}

void UsbConnector::ApplyCable() {
    UsbHostLink&             link  = Link();
    std::shared_ptr<UsbHost> host;
    UsbCable                 cable = UsbCable::kNone;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        host  = host_;
        cable = cable_;
    }
    link.Disconnect(cable == UsbCable::kNone);
    link_host_ = cable == UsbCable::kHostPort ? std::move(host) : nullptr;
    if (cable == UsbCable::kHostPort) link.Connect();
}

std::shared_ptr<UsbHost> UsbConnector::LinkHost() const {
    return link_host_ && link_host_ == Host() ? link_host_ : nullptr;
}

void UsbConnector::OnShutdown() {
    if (std::shared_ptr<UsbHost> host = Host()) host->Close();
}

const UsbHostType* UsbConnector::FindType(const std::string& type_id) const {
    for (const UsbHostType& type : types_) {
        if (type.insertable.id == type_id) return &type;
    }
    return nullptr;
}

std::shared_ptr<UsbHost> UsbConnector::Host() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return host_;
}

void UsbConnector::InsertHost(const std::string& type_id, const std::string& answer) {
    Plug(*FindType(type_id), answer);
}

UsbCable UsbConnector::Cable() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return cable_;
}

void UsbConnector::AddChangeListener(std::function<void()> fn) { listeners_.Add(std::move(fn)); }

std::optional<InsertedItem> UsbConnector::Inserted() const {
    std::shared_ptr<UsbHost> host = Host();
    if (!host) return std::nullopt;
    return host->Item();
}

std::vector<InsertableType> UsbConnector::Accepted() const {
    std::vector<InsertableType> accepted;
    for (const UsbHostType& type : types_) accepted.push_back(type.insertable);
    return accepted;
}

void UsbConnector::InsertAccepted(const std::string& type_id, const std::string&, const std::string& argument) {
    const UsbHostType* type = FindType(type_id);
    if (!type->request_id) {
        Plug(*type, argument);
        return;
    }
    MachineRequest request;
    request.kind       = type->request_kind;
    request.id         = type->request_id;
    request.object     = this;
    request.extensions = type->extensions;
    if (type->recommended) request.recommended_text = type->recommended;
    emu_.Get<MachineRequests>().Ask(std::move(request), [this, type](const MachineReply& reply) {
        if (reply.cancelled) return;
        Plug(*type, type->request_kind == MachineRequestKind::kPath ? reply.path : reply.text);
    });
}

UsbHost::Lost UsbConnector::LostFor(const std::shared_ptr<UsbHost>& host) {
    std::weak_ptr<UsbHost> weak = host;
    return [this, weak](UsbHostFailure failure) {
        emu_.Get<DeferredJobs>().Post([this, weak, failure = std::move(failure)] {
            std::shared_ptr<UsbHost> lost = weak.lock();
            if (!lost || lost != Host()) return;
            Failed(failure.reason, failure.code, failure.subject);
            Eject();
        });
    };
}

void UsbConnector::Plug(const UsbHostType& type, const std::string& text) {
    std::shared_ptr<UsbHost> host = type.create(text);
    std::shared_ptr<UsbHost> old  = Host();
    if (old) old->Close();
    UsbHostFailure failure;
    if (!host->Open(Link(), LostFor(host), failure)) {
        if (old) {
            {
                auto frozen = emu_.Get<EmulationFreeze>().WorkerSection();
                SetHost(nullptr);
            }
            ReportEjected();
        }
        Failed(failure.reason, failure.code, failure.subject);
        return;
    }
    {
        auto frozen = emu_.Get<EmulationFreeze>().WorkerSection();
        SetHost(host);
    }
    if (old) ReportEjected();
    ReportInserted();
}

bool UsbConnector::CloseHost() {
    std::shared_ptr<UsbHost> old = Host();
    if (!old) return false;
    old->Close();
    return true;
}

void UsbConnector::Eject() {
    if (!CloseHost()) return;
    {
        auto frozen = emu_.Get<EmulationFreeze>().WorkerSection();
        SetHost(nullptr);
    }
    ReportEjected();
}

void UsbConnector::EjectFrozen() {
    if (!CloseHost()) return;
    SetHost(nullptr);
    ReportEjected();
}

void UsbConnector::SetHost(std::shared_ptr<UsbHost> host) {
    bool changed = false;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        const bool swap = host_ && host && host_ != host;
        host_           = std::move(host);
        resume_link_    = false;
        changed         = PresentLocked(swap);
    }
    if (changed) CableChanged();
}

UsbCable UsbConnector::TargetLocked() const {
    return host_ ? host_->Cable() : UsbCable::kNone;
}

bool UsbConnector::PresentLocked(bool replug) {
    if (gap_.IsOpen()) return false;
    const UsbCable target = TargetLocked();
    if (target == cable_ && !(replug && cable_ != UsbCable::kNone)) return false;
    if (cable_ != UsbCable::kNone && target != UsbCable::kNone) {
        cable_ = UsbCable::kNone;
        gap_.Open();
        return true;
    }
    cable_ = target;
    return true;
}

void UsbConnector::GapClosed() {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        cable_ = TargetLocked();
        if (cable_ == UsbCable::kNone) return;
    }
    CableChanged();
}

void UsbConnector::CableChanged() {
    listeners_.Call();
    emu_.Get<DeferredJobs>().PostToGuestThread([this] { ApplyCable(); });
}

void UsbConnector::LinkEnumerated(const UsbEnumeration& enumeration) {
    if (std::shared_ptr<UsbHost> host = LinkHost()) host->LinkEnumerated(enumeration);
}

void UsbConnector::LinkLost() {
    if (std::shared_ptr<UsbHost> host = LinkHost()) host->LinkLost();
}

void UsbConnector::TransferDone(const UsbTransfer& transfer, UsbTransferStatus status) {
    if (transfer.in) MarkRx();
    else             MarkTx();
    if (std::shared_ptr<UsbHost> host = LinkHost()) host->TransferDone(transfer, status);
}

void UsbConnector::SaveObjectState(StateWriter& w) const {
    std::shared_ptr<UsbHost> host;
    UsbCable                 cable = UsbCable::kNone;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        host  = host_;
        cable = cable_;
    }
    const std::string type  = host ? host->Item().type_id : std::string();
    const uint32_t    bytes = static_cast<uint32_t>(type.size());
    w.Write("usb_host_type_bytes", bytes);
    if (bytes != 0u) w.WriteBytes("usb_host_type", type.data(), bytes);
    if (host) {
        host->SaveState(w);
        if (host->ResumesLink()) link_->SaveState(w);
    }
    w.Write<uint8_t>("usb_cable", static_cast<uint8_t>(cable));
    gap_.Save(w);
}

void UsbConnector::RestoreObjectState(StateReader& r) {
    uint32_t bytes = 0u;
    r.Read("usb_host_type_bytes", bytes);
    std::string type(bytes, '\0');
    if (bytes != 0u) r.ReadBytes("usb_host_type", type.data(), bytes);
    std::shared_ptr<UsbHost> current = Host();
    std::shared_ptr<UsbHost> host;
    if (!type.empty()) {
        const UsbHostType* known = FindType(type);
        if (!known) r.Reject("usb connector %s: no inserted type '%s' on this board", identity_.id.c_str(), type.c_str());
        if (current && current->Item().type_id == type) host = current;
        else                                            host = known->create(std::string());
        host->RestoreState(r);
        if (host->ResumesLink()) Link().RestoreState(r);
    }
    uint8_t cable = 0u;
    r.Read("usb_cable", cable);
    gap_.Restore(r);
    if (current && current != host) current->Close();
    UsbHostFailure failure;
    if (host && !host->Open(Link(), LostFor(host), failure)) host.reset();
    const bool resume = host && host->ResumesLink();
    link_host_ = resume ? host : nullptr;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        host_        = host;
        resume_link_ = resume;
        cable_       = static_cast<UsbCable>(cable);
        PresentLocked();
    }
    if (resume) listeners_.Call();
    else        CableChanged();
    if (current && current != host) ReportEjected();
    if (host && current != host) ReportInserted();
    if (failure.reason) Failed(failure.reason, failure.code, failure.subject);
    gap_.PostRestore();
    if (resume) Link().Resume();
}

}
