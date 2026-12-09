#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/log.h>
#include <cerfcore/host/machine_indicators.h>
#include <cerfcore/host/machine_object_tree.h>
#include <cerfcore/host/machine_socket.h>
#include <cerfcore/state/emulation_freeze.h>
#include <cerfcore/state/hibernation.h>
#include <cerfcore/state/state_stream.h>
#include "../../core/deferred_jobs.h"
#include "../../peripherals/socket_replug_gap.h"
#include "../../socs/msm8255/msm8255_handset_remote_server.h"
#include "nokia_sea_ray_family_id.h"

#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace cerfcore {

namespace {

constexpr char kObjectId[]       = "headset_jack";
constexpr char kObjectName[]     = "Headset jack";
constexpr char kButtonId[]       = "button";
constexpr char kButtonName[]     = "Headset button";
constexpr char kHeadsetId[]      = "headset";
constexpr char kHeadsetName[]    = "Headset";
constexpr char kHeadphonesId[]   = "headphones";
constexpr char kHeadphonesName[] = "Headphones";
constexpr char kInsert[]         = "insert";

class NokiaSeaRayHeadsetJack : public Service, public MachineSocket {
public:
    explicit NokiaSeaRayHeadsetJack(CerfEmulator& emu)
        : Service(emu), button_(*this, emu), gap_(emu, [this] { Apply(); }) {}

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::NokiaSeaRay;
    }

    void OnReady() override {
        auto& tree = emu_.Get<MachineObjectTree>();
        tree.Add(this);
        tree.Add(&button_, this);
        emu_.Get<Hibernation>().RegisterPostRestoreListener([this] {
            emu_.Get<DeferredJobs>().PostToGuestThread([this] {
                auto& server = emu_.Get<Msm8255HandsetRemoteServer>();
                server.ReportHeadsetButton(false);
                server.SetAccessory(Presented());
            });
        });
    }

    std::string       ObjectId() const override { return kObjectId; }
    std::string       ObjectName() const override { return kObjectName; }
    MachineObjectKind ObjectKind() const override { return MachineObjectKind::kAudioJack; }

    std::optional<InsertedItem> Inserted() const override {
        switch (Current()) {
        case HandsetAccessory::kHeadset:    return InsertedItem{kHeadsetId, kHeadsetName, NoCardFacts{}};
        case HandsetAccessory::kHeadphones: return InsertedItem{kHeadphonesId, kHeadphonesName, NoCardFacts{}};
        case HandsetAccessory::kNone:       break;
        }
        return std::nullopt;
    }

    std::vector<InsertableType> Accepted() const override {
        return {InsertableType{kHeadsetId, kHeadsetName, {InsertCommand{kInsert, {}}}},
                InsertableType{kHeadphonesId, kHeadphonesName, {InsertCommand{kInsert, {}}}}};
    }

    void Eject() override {
        if (Current() == HandsetAccessory::kNone) return;
        Set(HandsetAccessory::kNone);
        ReportEjected();
    }

    void SaveObjectState(StateWriter& w) const override {
        w.Write<uint8_t>("headset_jack_accessory", static_cast<uint8_t>(Current()));
        gap_.Save(w);
    }

    void RestoreObjectState(StateReader& r) override {
        uint8_t value = 0u;
        r.Read("headset_jack_accessory", value);
        const HandsetAccessory old = Current();
        const auto             now = static_cast<HandsetAccessory>(value);
        {
            std::lock_guard<std::mutex> lk(mtx_);
            accessory_ = now;
        }
        gap_.Restore(r);
        PublishButton();
        if (old != HandsetAccessory::kNone && old != now) ReportEjected();
        if (now != HandsetAccessory::kNone && old != now) ReportInserted();
        gap_.PostRestore();
    }

protected:
    void InsertAccepted(const std::string& type_id, const std::string&, const std::string&) override {
        const HandsetAccessory old = Current();
        const HandsetAccessory now = type_id == kHeadsetId ? HandsetAccessory::kHeadset : HandsetAccessory::kHeadphones;
        if (old == now) return;
        Set(now);
        if (old != HandsetAccessory::kNone) ReportEjected();
        ReportInserted();
    }

private:
    class Button final : public MachineButton {
    public:
        Button(NokiaSeaRayHeadsetJack& owner, CerfEmulator& emu) : MachineButton(emu), owner_(owner) {}
        std::string ObjectId() const override { return kButtonId; }
        std::string ObjectName() const override { return kButtonName; }
        bool        Available() const override { return owner_.Presented() == HandsetAccessory::kHeadset; }
        void        AvailabilityChanged() { Changed(); }

    private:
        bool Pressed() override { return owner_.PressButton(true); }
        void Released() override { owner_.PressButton(false); }

        NokiaSeaRayHeadsetJack& owner_;
    };

    HandsetAccessory Current() const {
        std::lock_guard<std::mutex> lk(mtx_);
        return accessory_;
    }

    void Set(HandsetAccessory accessory) {
        auto             frozen = emu_.Get<EmulationFreeze>().WorkerSection();
        HandsetAccessory old    = HandsetAccessory::kNone;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            old        = accessory_;
            accessory_ = accessory;
        }
        LOG(Machine, "[HEADSET] jack accessory %u\n", static_cast<unsigned>(accessory));
        if (old != HandsetAccessory::kNone) gap_.Open();
        Apply();
    }

    HandsetAccessory Presented() const { return gap_.IsOpen() ? HandsetAccessory::kNone : Current(); }

    void Apply() {
        PublishButton();
        emu_.Get<DeferredJobs>().PostToGuestThread(
            [this] { emu_.Get<Msm8255HandsetRemoteServer>().SetAccessory(Presented()); });
    }

    void PublishButton() {
        std::lock_guard<std::mutex> lk(publish_mtx_);
        const bool                  available = button_.Available();
        if (available == button_available_) return;
        button_available_ = available;
        button_.AvailabilityChanged();
    }

    bool PressButton(bool down) {
        if (down && Presented() != HandsetAccessory::kHeadset) return false;
        emu_.Get<DeferredJobs>().PostToGuestThread(
            [this, down] { emu_.Get<Msm8255HandsetRemoteServer>().ReportHeadsetButton(down); });
        return true;
    }

    Button             button_;
    SocketReplugGap    gap_;
    mutable std::mutex mtx_;
    HandsetAccessory   accessory_ = HandsetAccessory::kNone;
    std::mutex         publish_mtx_;
    bool               button_available_ = false;
};

}

REGISTER_SERVICE(NokiaSeaRayHeadsetJack);

}
