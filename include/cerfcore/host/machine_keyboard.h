#pragma once

#include "keyboard_map.h"
#include "machine_object.h"

#include <cstdint>
#include <vector>

namespace cerfcore {

class MachineKeyboard : public MachineObject {
public:
    MachineObjectKind ObjectKind() const override { return MachineObjectKind::kKeyboard; }

    virtual const std::vector<KeyBinding>& Bindings() const = 0;
    virtual bool Key(uint8_t vk, bool key_up)             = 0;
    virtual bool Held(uint8_t vk) const                   = 0;
    virtual bool Available() const                        = 0;
};

}
