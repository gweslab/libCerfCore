#include "nec_upd89041_window.h"

namespace cerfcore {

namespace {

using namespace cerf_nec_upd89041_detail;

constexpr uint32_t kOffJacketBus       = 0x00u;
constexpr uint32_t kOffWord04          = 0x04u;
constexpr uint32_t kOffJacketPin       = 0x10u;
constexpr uint32_t kOffJacketIrqEnable = 0x14u;
constexpr uint32_t kOffWord20          = 0x20u;
constexpr uint32_t kOffWord24          = 0x24u;
constexpr uint32_t kOffWord2C          = 0x2Cu;
constexpr uint32_t kOffWord34          = 0x34u;
constexpr uint32_t kOffDmaErrors       = 0x50u;
constexpr uint32_t kOffDmaErrorClear   = 0x54u;
constexpr uint32_t kOffEventMask       = 0x58u;

constexpr uint16_t kJacketAbsent    = 0x0040u;
constexpr uint16_t kPinEnable       = 0x0008u;
constexpr uint16_t kJacketIrqEnable = 0x0001u;
constexpr uint16_t kDmaErrorBits    = 0x0007u;
constexpr uint16_t kWord20Bits      = 0x0001u;
constexpr uint16_t kWord24Bits      = 0x0001u;
constexpr uint16_t kWord2CBits      = 0x0001u;
constexpr uint16_t kWord34Bits      = 0x00FFu;
constexpr uint16_t kEventBits       = 0x000Fu;

constexpr RegWindowModel SocketStatusModel() {
    RegWindowModel m = WordWindow(0x0A001B00u, 0x5Cu);
    SetAcceptedWord(m, kOffJacketBus, ReadKind::kZero, 0x0000u);
    SetAcceptedWord(m, kOffWord04, ReadKind::kFatal, 0x0000u);
    SetGuardedWord(m, kOffJacketPin, {.inputs = kJacketAbsent, .settable = kPinEnable});
    SetGuardedWord(m, kOffJacketIrqEnable, {.settable = kJacketIrqEnable});
    SetGuardedWord(m, kOffWord20, {.settable = kWord20Bits});
    SetGuardedWord(m, kOffWord24, {.settable = kWord24Bits});
    SetAcceptedWord(m, kOffWord2C, ReadKind::kFatal, kWord2CBits);
    SetAcceptedWord(m, kOffWord34, ReadKind::kFatal, kWord34Bits);
    SetWord(m, kOffDmaErrors, ReadKind::kZero, WriteKind::kFatal);
    SetAcceptedWord(m, kOffDmaErrorClear, ReadKind::kZero, kDmaErrorBits);
    SetGuardedWord(m, kOffEventMask, {.settable = kEventBits});
    return m;
}

constexpr RegWindowModel kSocketStatusModel = SocketStatusModel();

using NecUpd89041SocketStatus = NecUpd89041Window<kSocketStatusModel>;

}

REGISTER_SERVICE(NecUpd89041SocketStatus);

}
