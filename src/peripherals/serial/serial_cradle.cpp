#include "serial_cradle.h"

#include "modem_personality.h"
#include "serial_endpoint.h"
#include "serial_host_links.h"
#include "serial_link_commands.h"
#include "../targus_stowaway/stowaway_keyboard.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/machine_object_tree.h>
#include "../../core/deferred_jobs.h"
#include <cerfcore/core/utf16.h>
#include <cerfcore/state/emulation_freeze.h>
#include <cerfcore/state/state_stream.h>

#include <cstdint>
#include <utility>

namespace cerfcore {

namespace {

constexpr char kModemName[]    = "Serial Modem";
constexpr char kForwardName[]  = "Serial Port Forwarder";
constexpr char kStowawayName[] = "Stowaway Keyboard";

}

SerialCradle::SerialCradle(CerfEmulator& emu, SerialEndpointPort& port, ObjectIdentity identity,
                           SerialCradleMount mount)
    : emu_(emu), port_(port), identity_(std::move(identity)), mount_(mount), keyboard_(emu) {}

SerialCradle::~SerialCradle() = default;

void SerialCradle::OnShutdown() {
    Plugged                         before = Plugged::None;
    std::lock_guard<std::mutex>     plug(plug_mtx_);
    std::unique_ptr<SerialEndpoint> retired;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        ++generation_;
        shut_down_ = true;
        before     = plugged_;
        UnseatLocked(SerialPlugCause::kLive, retired);
        plugged_ = Plugged::None;
    }
    Reseat(before, Plugged::None);
}

void SerialCradle::SaveCradleState(StateWriter& w) {
    std::lock_guard<std::mutex> lk(mtx_);
    w.Write<uint8_t>("kind", static_cast<uint8_t>(plugged_));
    const std::u16string link = Utf8ToUtf16(link_);
    const uint32_t n = static_cast<uint32_t>(link.size());
    w.Write("link_count", n);
    if (n) w.WriteBytes("link", link.data(), n * sizeof(char16_t));
}

void SerialCradle::RestoreCradleState(StateReader& r) {
    Plugged                         before = Plugged::None;
    Plugged                         after  = Plugged::None;
    HostSideFailure                 failure;
    std::lock_guard<std::mutex>     plug(plug_mtx_);
    std::unique_ptr<SerialEndpoint> retired;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        uint8_t k = 0;
        r.Read("kind", k);
        uint32_t n = 0;
        r.Read("link_count", n);
        std::u16string link(n, u'\0');
        if (n) r.ReadBytes("link", link.data(), n * sizeof(char16_t));
        before  = plugged_;
        failure = SetPluggedLocked(static_cast<Plugged>(k), Utf16ToUtf8(link), SerialPlugCause::kRestore, retired);
        after   = plugged_;
    }
    Reseat(before, after);
    Announce(before, after, std::move(failure));
}

void SerialCradle::Reseat(Plugged before, Plugged after) {
    auto& tree = emu_.Get<MachineObjectTree>();
    if (before == Plugged::Stowaway) tree.Remove(&keyboard_);
    if (after == Plugged::Stowaway) tree.Add(&keyboard_, this);
}

void SerialCradle::UnseatLocked(SerialPlugCause cause, std::unique_ptr<SerialEndpoint>& retired) {
    if (endpoint_ == &keyboard_) keyboard_.Unplug(port_, cause);
    else if (endpoint_) port_.Disconnect(*endpoint_, cause);
    endpoint_ = nullptr;
    retired   = std::move(owned_);
}

HostSideFailure SerialCradle::SetPluggedLocked(Plugged plugged, std::string link, SerialPlugCause cause,
                                               std::unique_ptr<SerialEndpoint>& retired) {
    UnseatLocked(cause, retired);

    plugged_ = plugged;
    link_    = std::move(link);
    facts_   = SerialLinkFacts{};
    ++generation_;

    if (plugged == Plugged::None) return {};

    if (plugged == Plugged::Stowaway) {
        endpoint_ = &keyboard_;
        keyboard_.Plug(port_, cause);
        return {};
    }
    if (plugged == Plugged::Modem) {
        owned_ = std::make_unique<ModemPersonality>(emu_, "ppp:" + identity_.id);
    } else {
        SerialHostLinks::Link made = emu_.Get<SerialHostLinks>().Make(link_);
        if (!made.endpoint) {
            plugged_ = Plugged::None;
            link_.clear();
            return std::move(made.failure);
        }
        const uint64_t gen  = generation_;
        DeferredJobs*  jobs = &emu_.Get<DeferredJobs>();
        made.endpoint->SetOnBridgeDead([this, gen, jobs](const char* reason, uint32_t code) {
            jobs->Post([this, gen, reason, code] { ReportFailure(gen, reason, code); });
        });
        facts_ = std::move(made.facts);
        owned_ = std::move(made.endpoint);
    }

    endpoint_ = owned_.get();
    port_.Connect(*endpoint_, cause);
    return {};
}

void SerialCradle::Announce(Plugged before, Plugged after, HostSideFailure failure) {
    if (before != Plugged::None) ReportEjected();
    if (after != Plugged::None) ReportInserted();
    if (!failure.reason.empty()) Failed(std::move(failure.reason), failure.code, std::move(failure.subject));
}

void SerialCradle::Replug(Plugged plugged, std::string link) {
    Plugged         before = Plugged::None;
    Plugged         after  = Plugged::None;
    HostSideFailure failure;
    for (;;) {
        uint64_t gen = 0;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            if (shut_down_ || (plugged == Plugged::None && plugged_ == Plugged::None)) return;
            if (endpoint_) endpoint_->StopHostIo();
            gen = generation_;
        }
        auto                            frozen = emu_.Get<EmulationFreeze>().WorkerSection();
        std::lock_guard<std::mutex>     plug(plug_mtx_);
        std::unique_ptr<SerialEndpoint> retired;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            if (shut_down_) return;
            if (generation_ != gen) continue;
            before  = plugged_;
            failure = SetPluggedLocked(plugged, std::move(link), SerialPlugCause::kLive, retired);
            after   = plugged_;
        }
        Reseat(before, after);
        break;
    }
    Announce(before, after, std::move(failure));
}

void SerialCradle::UnplugAt(uint64_t gen) {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        if (generation_ != gen) return;
        if (endpoint_) endpoint_->StopHostIo();
    }
    auto frozen = emu_.Get<EmulationFreeze>().WorkerSection();
    UnplugFrozen(gen);
}

void SerialCradle::EjectFrozen() { UnplugFrozen(std::nullopt); }

void SerialCradle::UnplugFrozen(std::optional<uint64_t> gen) {
    Plugged                         before = Plugged::None;
    std::lock_guard<std::mutex>     plug(plug_mtx_);
    std::unique_ptr<SerialEndpoint> retired;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        if (gen && generation_ != *gen) return;
        before = plugged_;
        SetPluggedLocked(Plugged::None, {}, SerialPlugCause::kLive, retired);
    }
    Reseat(before, Plugged::None);
    Announce(before, Plugged::None, {});
}

void SerialCradle::ReportFailure(uint64_t gen, const char* reason, uint32_t code) {
    std::string address;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        if (generation_ != gen) return;
        address = facts_.host_port;
    }
    Failed(reason, code, std::move(address));
    UnplugAt(gen);
}

std::optional<InsertedItem> SerialCradle::Inserted() const {
    std::lock_guard<std::mutex> lk(mtx_);
    switch (plugged_) {
        case Plugged::Modem: return InsertedItem{kModemId, kModemName, NoCardFacts{}};
        case Plugged::Link:     return InsertedItem{kForwardId, kForwardName, facts_};
        case Plugged::Stowaway: return InsertedItem{kStowawayId, kStowawayName, NoCardFacts{}};
        case Plugged::None:     return std::nullopt;
    }
    return std::nullopt;
}

std::vector<InsertableType> SerialCradle::Accepted() const {
    std::vector<InsertableType> types{
        InsertableType{kModemId, kModemName, {InsertCommand{"insert", {}}}},
        InsertableType{kForwardId, kForwardName, emu_.Get<SerialLinkCommands>().Commands()},
    };
    if (mount_ == SerialCradleMount::kMachine)
        types.push_back(InsertableType{kStowawayId, kStowawayName, {InsertCommand{"insert", {}}}});
    return types;
}

void SerialCradle::InsertAccepted(const std::string& type_id, const std::string& command_id,
                                  const std::string& argument) {
    if (type_id == kModemId) {
        Replug(Plugged::Modem, {});
        return;
    }
    if (type_id == kStowawayId) {
        Replug(Plugged::Stowaway, {});
        return;
    }
    emu_.Get<SerialLinkCommands>().Run(
        *this, command_id, argument, [this](const std::string& link) { Replug(Plugged::Link, link); },
        [this](const char* reason, std::string subject) { Failed(reason, 0, std::move(subject)); });
}

void SerialCradle::Eject() { Replug(Plugged::None, {}); }

}
