#pragma once

#include "../core/service.h"

#include <cstdint>
#include <vector>

namespace cerfcore {

struct KeyBinding {
    uint8_t     vk;
    uint32_t    device_code;
    const char* guest_label;
    uint8_t     layer;
    uint8_t     holds_layer;
};

struct SpecialKey {
    uint8_t     vk;
    const char* guest_label;
};

class KeyBindingTable {
public:
    explicit KeyBindingTable(const std::vector<KeyBinding>& bindings) : bindings_(bindings) {}

    std::vector<SpecialKey> SpecialKeys() const;

    bool BaseDeviceCode(uint8_t vk, uint32_t& out) const;
    bool LayerDeviceCode(uint8_t vk, uint8_t layer, uint32_t& out) const;
    uint8_t HeldLayer(uint8_t vk) const;
    const char* GuestLabel(uint8_t vk, uint8_t layer) const;

private:
    const KeyBinding* LayerBinding(uint8_t vk, uint8_t layer) const;

    const std::vector<KeyBinding>& bindings_;
};

class KeyboardMap : public Service {
public:
    using Service::Service;
    ~KeyboardMap() override = default;

    virtual const std::vector<KeyBinding>& Bindings() const = 0;

    std::vector<SpecialKey> SpecialKeys() const { return KeyBindingTable(Bindings()).SpecialKeys(); }

    bool BaseDeviceCode(uint8_t vk, uint32_t& out) const { return KeyBindingTable(Bindings()).BaseDeviceCode(vk, out); }
    bool LayerDeviceCode(uint8_t vk, uint8_t layer, uint32_t& out) const {
        return KeyBindingTable(Bindings()).LayerDeviceCode(vk, layer, out);
    }
    uint8_t HeldLayer(uint8_t vk) const { return KeyBindingTable(Bindings()).HeldLayer(vk); }
    const char* GuestLabel(uint8_t vk, uint8_t layer) const { return KeyBindingTable(Bindings()).GuestLabel(vk, layer); }
};

}
