#pragma once

#include "nec_upd89041_interrupts.h"
#include "nec_upd89041_unit.h"

#include <cstdint>

namespace cerfcore {

namespace cerf_nec_upd89041_detail {

template <class Unit, uint32_t kSource, UnitWidth kWidth = UnitWidth::kWord>
class NecUpd89041SourceUnit : public NecUpd89041Unit<Unit, kWidth> {
    using Base = NecUpd89041Unit<Unit, kWidth>;

public:
    using Base::Base;

    void OnReady() override {
        interrupts_ = &this->emu_.template Get<NecUpd89041Interrupts>();
        Base::OnReady();
    }

    void PostRestore() override { Changed(); }

protected:
    void Changed() override {
        interrupts_->PublishSource(kSource, [this] { return this->unit_.IrqPending(); });
    }

private:
    NecUpd89041Interrupts* interrupts_ = nullptr;
};

}

}
