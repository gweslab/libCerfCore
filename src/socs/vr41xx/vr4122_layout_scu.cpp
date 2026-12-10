#include "vr4122_layout_scu.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>
#include "../vr4122/vr4122_id.h"
#include "../vr4131/vr4131_id.h"
#include "vr41xx_icu.h"

#include <string_view>

namespace cerfcore {

REGISTER_SERVICE_AS(Vr4122LayoutScu, Vr41xxIllegalAccessRecorder);

namespace {

constexpr uint16_t kRsvErr = 1u << 0;

}

bool Vr4122LayoutScu::ShouldRegister() {
    const std::string_view soc = emu_.Get<BoardContext>().GetSocId();
    return soc == SocId::Vr4122 || soc == SocId::Vr4131;
}

void Vr4122LayoutScu::OnReady() {
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) {
        {
            std::lock_guard<std::mutex> lk(mtx_);
            error_address_ = 0;
            request_       = 0;
        }
        Publish(false);
    });
}

void Vr4122LayoutScu::Record(uint32_t pa, cerfengine::MipsAccess) {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        error_address_ = pa;
        request_      |= kRsvErr;
    }
    Publish(true);
}

uint16_t Vr4122LayoutScu::ErrorAddressLow() {
    std::lock_guard<std::mutex> lk(mtx_);
    return static_cast<uint16_t>(error_address_);
}

uint16_t Vr4122LayoutScu::ErrorAddressHigh() {
    std::lock_guard<std::mutex> lk(mtx_);
    return static_cast<uint16_t>(error_address_ >> 16);
}

uint16_t Vr4122LayoutScu::InterruptRequest() {
    std::lock_guard<std::mutex> lk(mtx_);
    return request_;
}

void Vr4122LayoutScu::SaveState(StateWriter& w) {
    std::lock_guard<std::mutex> lk(mtx_);
    w.Write("scu_error_address", error_address_);
    w.Write("scu_request", request_);
}

void Vr4122LayoutScu::RestoreState(StateReader& r) {
    std::lock_guard<std::mutex> lk(mtx_);
    r.Read("scu_error_address", error_address_);
    r.Read("scu_request", request_);
}

void Vr4122LayoutScu::PostRestore() {
    bool level;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        level = request_ != 0u;
    }
    Publish(level);
}

void Vr4122LayoutScu::Publish(bool level) {
    emu_.Get<Vr41xxIcu>().SetScuSource(level);
}

}
