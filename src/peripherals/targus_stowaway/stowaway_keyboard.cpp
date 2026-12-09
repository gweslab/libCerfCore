#include "stowaway_keyboard.h"

#include "stowaway_keyboard_source.h"
#include "../serial/serial_line.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/state/emulation_freeze.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint8_t kHello[]    = {0xFAu, 0xFDu};
constexpr uint8_t kReleaseBit = 0x80u;
constexpr uint8_t kCodeMask   = 0x7Fu;
constexpr char    kObjectId[]   = "stowaway";
constexpr char    kObjectName[] = "Stowaway Keyboard";
constexpr char    kLabelFn[]    = "Fn";

const std::vector<KeyBinding> kBindings = {
    {'1', 0x00, nullptr, 0, 0},  {'2', 0x01, nullptr, 0, 0},  {'3', 0x02, nullptr, 0, 0},
    {'Z', 0x03, nullptr, 0, 0},  {'4', 0x04, nullptr, 0, 0},  {'5', 0x05, nullptr, 0, 0},
    {'6', 0x06, nullptr, 0, 0},  {'7', 0x07, nullptr, 0, 0},  {0x7B, 0x08, kLabelFn, 0, 0},
    {'Q', 0x09, nullptr, 0, 0},  {'W', 0x0A, nullptr, 0, 0},  {'E', 0x0B, nullptr, 0, 0},
    {'R', 0x0C, nullptr, 0, 0},  {'T', 0x0D, nullptr, 0, 0},  {'Y', 0x0E, nullptr, 0, 0},
    {0xC0, 0x0F, nullptr, 0, 0}, {'X', 0x10, nullptr, 0, 0},  {'A', 0x11, nullptr, 0, 0},
    {'S', 0x12, nullptr, 0, 0},  {'D', 0x13, nullptr, 0, 0},  {'F', 0x14, nullptr, 0, 0},
    {'G', 0x15, nullptr, 0, 0},  {'H', 0x16, nullptr, 0, 0},  {0x20, 0x17, nullptr, 0, 0},
    {0x14, 0x18, nullptr, 0, 0}, {0x09, 0x19, nullptr, 0, 0}, {0x11, 0x1A, nullptr, 0, 0},
    {0xA2, 0x1A, nullptr, 0, 0}, {0xA3, 0x1A, nullptr, 0, 0}, {0x5B, 0x22, nullptr, 0, 0},
    {0x5C, 0x22, nullptr, 0, 0}, {0x12, 0x23, nullptr, 0, 0}, {0xA4, 0x23, nullptr, 0, 0},
    {0xA5, 0x23, nullptr, 0, 0}, {'C', 0x2C, nullptr, 0, 0},  {'V', 0x2D, nullptr, 0, 0},
    {'B', 0x2E, nullptr, 0, 0},  {'N', 0x2F, nullptr, 0, 0},  {0xBD, 0x30, nullptr, 0, 0},
    {0xBB, 0x31, nullptr, 0, 0}, {0x08, 0x32, nullptr, 0, 0}, {0xB4, 0x33, nullptr, 0, 0},
    {'8', 0x34, nullptr, 0, 0},  {'9', 0x35, nullptr, 0, 0},  {'0', 0x36, nullptr, 0, 0},
    {0x1C, 0x37, nullptr, 0, 0}, {0xDB, 0x38, nullptr, 0, 0}, {0xDD, 0x39, nullptr, 0, 0}, {0xDC, 0x3A, nullptr, 0, 0},
    {0xB5, 0x3B, nullptr, 0, 0}, {'U', 0x3C, nullptr, 0, 0},  {'I', 0x3D, nullptr, 0, 0},
    {'O', 0x3E, nullptr, 0, 0},  {'P', 0x3F, nullptr, 0, 0},  {0xDE, 0x40, nullptr, 0, 0},
    {0x0D, 0x41, nullptr, 0, 0}, {0xB6, 0x42, nullptr, 0, 0}, {'J', 0x44, nullptr, 0, 0},
    {'K', 0x45, nullptr, 0, 0},  {'L', 0x46, nullptr, 0, 0},  {0xBA, 0x47, nullptr, 0, 0},
    {0xBF, 0x48, nullptr, 0, 0}, {0x26, 0x49, nullptr, 0, 0}, {0xB7, 0x4A, nullptr, 0, 0},
    {'M', 0x4C, nullptr, 0, 0},  {0xBC, 0x4D, nullptr, 0, 0}, {0xBE, 0x4E, nullptr, 0, 0},
    {0xAC, 0x4F, nullptr, 0, 0}, {0x2E, 0x50, nullptr, 0, 0}, {0x25, 0x51, nullptr, 0, 0},
    {0x28, 0x52, nullptr, 0, 0}, {0x27, 0x53, nullptr, 0, 0}, {0x10, 0x58, nullptr, 0, 0},
    {0xA0, 0x58, nullptr, 0, 0}, {0xA1, 0x59, nullptr, 0, 0},
};

}

const std::vector<KeyBinding>& StowawayKeyboard::Table() { return kBindings; }

void StowawayKeyboard::Plug(SerialEndpointPort& port, SerialPlugCause cause) {
    emu_.Get<StowawayKeyboardSource>().Attach(this);
    port.Connect(*this, cause);
}

void StowawayKeyboard::Unplug(SerialEndpointPort& port, SerialPlugCause cause) {
    port.Disconnect(*this, cause);
    PowerChange change;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        change = PowerOffLocked();
    }
    emu_.Get<StowawayKeyboardSource>().Detach(this);
    Publish(change);
}

std::string StowawayKeyboard::ObjectId() const { return kObjectId; }

std::string StowawayKeyboard::ObjectName() const { return kObjectName; }

bool StowawayKeyboard::Key(uint8_t vk, bool key_up) {
    auto frozen = emu_.Get<EmulationFreeze>().WorkerSection();
    return KeyFrozen(vk, key_up);
}

bool StowawayKeyboard::KeyFrozen(uint8_t vk, bool key_up) {
    uint32_t code = 0;
    if (!KeyBindingTable(kBindings).BaseDeviceCode(vk, code)) return false;
    if (KeyCode(static_cast<uint8_t>(code), key_up)) Changed();
    return true;
}

bool StowawayKeyboard::Held(uint8_t vk) const {
    uint32_t code = 0;
    if (!KeyBindingTable(kBindings).BaseDeviceCode(vk, code)) return false;
    std::lock_guard<std::mutex> lk(mtx_);
    return held_.test(code & kCodeMask);
}

void StowawayKeyboard::OnGuestTx(const uint8_t* data, size_t n) {
    (void)data;
    (void)n;
}

void StowawayKeyboard::OnBreak(bool on) { (void)on; }

void StowawayKeyboard::OnControlLines(bool dtr, bool rts) {
    PowerChange change;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        const bool hello = dtr_ && dtr && rts && !rts_;
        change.power_edge = dtr != dtr_;
        dtr_              = dtr;
        rts_              = rts;
        if (!dtr_) change.released = ReleaseAllLocked();
        DriveLinesLocked();
        if (hello) uart_->PushRx(kHello, sizeof(kHello));
    }
    Publish(change);
}

void StowawayKeyboard::OnOpen() { PowerOff(); }

void StowawayKeyboard::OnClose() { PowerOff(); }

void StowawayKeyboard::PowerOff() {
    PowerChange change;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        change = PowerOffLocked();
        DriveLinesLocked();
    }
    Publish(change);
}

void StowawayKeyboard::Publish(PowerChange change) {
    if (change.power_edge) emu_.Get<StowawayKeyboardSource>().PowerChanged();
    if (change.power_edge || change.released) Changed();
}

StowawayKeyboard::PowerChange StowawayKeyboard::PowerOffLocked() {
    PowerChange change;
    change.power_edge = dtr_;
    change.released   = ReleaseAllLocked();
    dtr_              = false;
    rts_              = false;
    return change;
}

bool StowawayKeyboard::ReleaseAllLocked() {
    const bool any = held_.any();
    held_.reset();
    return any;
}

void StowawayKeyboard::ResendModemInputs() {
    std::lock_guard<std::mutex> lk(mtx_);
    DriveLinesLocked();
}

void StowawayKeyboard::PostRestore() {
    bool released = false;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        DriveLinesLocked();
        for (uint8_t key = 0; key < kKeyCount; ++key) {
            if (!held_.test(key)) continue;
            const uint8_t byte = static_cast<uint8_t>(key | kReleaseBit);
            uart_->PushRx(&byte, 1u);
        }
        released = ReleaseAllLocked();
    }
    emu_.Get<StowawayKeyboardSource>().PowerChanged();
    if (released) Changed();
}

void StowawayKeyboard::SaveState(StateWriter& w) {
    std::lock_guard<std::mutex> lk(mtx_);
    w.Write<uint8_t>("stowaway_dtr", dtr_ ? 1u : 0u);
    w.Write<uint8_t>("stowaway_rts", rts_ ? 1u : 0u);
    uint8_t held[kKeyCount / 8u] = {};
    for (uint8_t key = 0; key < kKeyCount; ++key)
        if (held_.test(key)) held[key / 8u] |= static_cast<uint8_t>(1u << (key % 8u));
    w.WriteBytes("stowaway_held", held, sizeof(held));
}

void StowawayKeyboard::RestoreState(StateReader& r) {
    uint8_t dtr = 0u;
    uint8_t rts = 0u;
    r.Read("stowaway_dtr", dtr);
    r.Read("stowaway_rts", rts);
    uint8_t held[kKeyCount / 8u] = {};
    r.ReadBytes("stowaway_held", held, sizeof(held));
    bool changed = false;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        std::bitset<kKeyCount> restored;
        for (uint8_t key = 0; key < kKeyCount; ++key) restored.set(key, (held[key / 8u] >> (key % 8u)) & 1u);
        changed = restored != held_ || dtr_ != (dtr != 0u);
        dtr_    = dtr != 0u;
        rts_    = rts != 0u;
        held_   = restored;
    }
    if (changed) Changed();
}

bool StowawayKeyboard::Available() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return dtr_;
}

bool StowawayKeyboard::KeyCode(uint8_t code, bool key_up) {
    std::lock_guard<std::mutex> lk(mtx_);
    const uint8_t key = code & kCodeMask;
    if (!dtr_ || held_.test(key) != key_up) return false;
    held_.set(key, !key_up);
    const uint8_t byte = static_cast<uint8_t>(key | (key_up ? kReleaseBit : 0u));
    uart_->PushRx(&byte, 1u);
    return true;
}

void StowawayKeyboard::DriveLinesLocked() { uart_->SetModemInputs(dtr_, false, false, dtr_); }

}
