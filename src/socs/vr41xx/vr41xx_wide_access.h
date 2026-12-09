#pragma once

#include <cstdint>

namespace cerfcore {

template <class Unit>
class Vr41xxDwordAsHalves : public Unit {
public:
    using Unit::Unit;

    uint64_t ReadDword(uint32_t addr) override { return this->ReadDwordAsHalves(addr); }
    void     WriteDword(uint32_t addr, uint64_t value) override { this->WriteDwordAsHalves(addr, value); }
};

template <class Unit>
class Vr41xxWideAsHalves : public Vr41xxDwordAsHalves<Unit> {
public:
    using Vr41xxDwordAsHalves<Unit>::Vr41xxDwordAsHalves;

    uint32_t ReadWord(uint32_t addr) override { return this->ReadWordAsHalves(addr); }
    void     WriteWord(uint32_t addr, uint32_t value) override { this->WriteWordAsHalves(addr, value); }
};

}
