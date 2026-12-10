#pragma once

#include "vr41xx_illegal_access_recorder.h"

#include <cstdint>
#include <mutex>

namespace cerfcore {

class StateWriter;
class StateReader;

class Vr41xxBusError : public Vr41xxIllegalAccessRecorder {
public:
    using Vr41xxIllegalAccessRecorder::Vr41xxIllegalAccessRecorder;

    bool ShouldRegister() override;
    void OnReady() override;

    void Record(uint32_t pa, cerfengine::MipsAccess acc) override;

    uint16_t ReadStatus();
    void     WriteStatus(uint16_t value);

    void SaveState(StateWriter& w);
    void RestoreState(StateReader& r);
    void PostRestore();

private:
    void Publish(bool level);

    std::mutex mtx_;
    bool       berrst_ = false;
};

}
