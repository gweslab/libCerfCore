#include "stowaway_keyboard_source.h"

#include "stowaway_keyboard.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/keyboard_router.h>

#include <algorithm>
#include <vector>

namespace cerfcore {

REGISTER_SERVICE(StowawayKeyboardSource);

void StowawayKeyboardSource::Attach(StowawayKeyboard* keyboard) {
    bool first = false;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        keyboards_.push_back(keyboard);
        first       = !registered_;
        registered_ = true;
    }
    if (first) emu_.Get<KeyboardRouter>().Register(this);
    emu_.Get<KeyboardRouter>().ReadinessChanged();
}

void StowawayKeyboardSource::Detach(StowawayKeyboard* keyboard) {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        std::erase(keyboards_, keyboard);
        for (StowawayKeyboard*& holder : holder_)
            if (holder == keyboard) holder = nullptr;
    }
    emu_.Get<KeyboardRouter>().ReadinessChanged();
}

void StowawayKeyboardSource::PowerChanged() { emu_.Get<KeyboardRouter>().ReadinessChanged(); }

StowawayKeyboard* StowawayKeyboardSource::TypingKeyboardLocked() const {
    for (auto it = keyboards_.rbegin(); it != keyboards_.rend(); ++it)
        if ((*it)->Available()) return *it;
    return nullptr;
}

bool StowawayKeyboardSource::SourceReady() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return TypingKeyboardLocked() != nullptr;
}

bool StowawayKeyboardSource::CanDeliverVk(uint8_t vk) const {
    uint32_t code = 0;
    return KeyBindingTable(StowawayKeyboard::Table()).BaseDeviceCode(vk, code);
}

std::vector<SpecialKey> StowawayKeyboardSource::SpecialKeys() const {
    return KeyBindingTable(StowawayKeyboard::Table()).SpecialKeys();
}

void StowawayKeyboardSource::OnHostKey(uint8_t vk, bool key_up) {
    if (!CanDeliverVk(vk)) return;
    std::lock_guard<std::mutex> lk(mtx_);
    StowawayKeyboard*& holder = holder_[vk];
    if (!key_up) holder = TypingKeyboardLocked();
    if (holder != nullptr) holder->KeyFrozen(vk, key_up);
    if (key_up) holder = nullptr;
}

}
