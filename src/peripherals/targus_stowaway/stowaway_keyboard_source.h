#pragma once

#include <cerfcore/host/keyboard_input.h>

#include <array>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace cerfcore {

class StowawayKeyboard;

class StowawayKeyboardSource : public KeyboardInput {
public:
    using KeyboardInput::KeyboardInput;

    void Attach(StowawayKeyboard* keyboard);
    void Detach(StowawayKeyboard* keyboard);
    void PowerChanged();

    void OnHostKey(uint8_t vk, bool key_up) override;
    bool CanDeliverVk(uint8_t vk) const override;
    std::vector<SpecialKey> SpecialKeys() const override;

    static constexpr char kSourceName[] = "Stowaway keyboard";
    std::string SourceId() const override { return "stowaway"; }
    std::string SourceName() const override { return kSourceName; }
    bool        Stock() const override { return false; }
    int         SourcePriority() const override { return 50; }
    bool        SourceReady() const override;

private:
    StowawayKeyboard* TypingKeyboardLocked() const;

    mutable std::mutex                 mtx_;
    std::vector<StowawayKeyboard*>     keyboards_;
    std::array<StowawayKeyboard*, 256> holder_{};
    bool                               registered_ = false;
};

}
