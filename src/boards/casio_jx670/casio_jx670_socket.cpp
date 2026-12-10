#include "casio_jx670_socket.h"

#include "casio_jx670_guest_writes.h"
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kOffSocketCtrlAC8  = 0x0AC8u;
constexpr uint32_t kOffCardDetectA008 = 0xA008u;
constexpr uint32_t kOffSocketA038     = 0xA038u;
constexpr uint32_t kOffSocketStatus   = 0xA03Cu;

constexpr uint32_t kCardDetectEmpty = 0x2u;

constexpr uint32_t kCtrlAC8Written = 0x003Cu;

}

void CasioJx670Socket::PowerOnRegisters() {
    socket_ctrl_ac8_ = socket_a038_ = 0;
}

bool CasioJx670Socket::TryReadWord(uint32_t off, uint32_t& out) const {
    switch (off) {
        case kOffSocketStatus:   out = 0u;               return true;
        case kOffSocketCtrlAC8:  out = socket_ctrl_ac8_; return true;
        case kOffSocketA038:     out = socket_a038_;     return true;
        case kOffCardDetectA008: out = kCardDetectEmpty; return true;
        default:                 return false;
    }
}

bool CasioJx670Socket::TryWriteWord(uint32_t off, uint32_t value) {
    switch (off) {
        case kOffSocketCtrlAC8:
            if (!SetsOnly(value, kCtrlAC8Written)) return false;
            socket_ctrl_ac8_ = value;
            return true;
        case kOffSocketA038:
            if (!SetsOnly(value, socket_a038_)) return false;
            socket_a038_ = value;
            return true;
        default:
            return false;
    }
}

void CasioJx670Socket::SaveState(StateWriter& w) const {
    w.Write("socket_ctrl_ac8", socket_ctrl_ac8_);
    w.Write("socket_a038", socket_a038_);
}

void CasioJx670Socket::RestoreState(StateReader& r) {
    r.Read("socket_ctrl_ac8", socket_ctrl_ac8_);
    r.Read("socket_a038", socket_a038_);
}

}
