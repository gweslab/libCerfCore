#include "eeprom_93cxx.h"

#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/log.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint8_t  kOpcodeBits    = 2u;
constexpr uint8_t  kDataBits      = 16u;
constexpr uint8_t  kSpecialBits   = 2u;
constexpr uint32_t kOpcodeSpecial = 0u;
constexpr uint32_t kOpcodeWrite   = 1u;
constexpr uint32_t kOpcodeRead    = 2u;
constexpr uint32_t kSpecialEwds   = 0u;
constexpr uint32_t kSpecialWral   = 1u;
constexpr uint32_t kSpecialEral   = 2u;

}

Eeprom93cxx::Eeprom93cxx(CerfEmulator& emu)
    : Service(emu), storage_([this](const char* message) { emu_.Get<Fatal>().UserError("%s", message); }) {}

void Eeprom93cxx::OnReady() {
    cells_.fill(0xFFu);
    storage_.Bind(PartName(), StoragePath(), cells_.data(), 2u * WordCount());
    PowerOn();
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
        if (kind == ResetLineKind::Rtc) PowerOn();
    });
}

void Eeprom93cxx::PowerOn() {
    phase_         = Phase::kStandby;
    command_       = 0u;
    bits_          = 0u;
    word_          = 0u;
    out_word_      = 0u;
    out_bits_      = 0u;
    data_          = 0u;
    write_all_     = false;
    write_enabled_ = false;
    programmed_    = false;
    status_        = false;
    do_            = false;
    cs_ = clk_ = di_ = false;
}

void Eeprom93cxx::SetCs(bool level) {
    if (level == cs_) return;
    cs_ = level;
    if (level) {
        phase_ = Phase::kStart;
        return;
    }
    if (programmed_) status_ = true;
    programmed_ = false;
    phase_      = Phase::kStandby;
}

void Eeprom93cxx::SetClk(bool level) {
    const bool rising = level && !clk_;
    clk_ = level;
    if (rising && cs_) ClockRise();
}

bool Eeprom93cxx::DoDriven() const {
    return phase_ == Phase::kReadData || (phase_ == Phase::kStart && status_);
}

bool Eeprom93cxx::Do() const { return phase_ == Phase::kReadData ? do_ : true; }

void Eeprom93cxx::ClockRise() {
    switch (phase_) {
        case Phase::kStart:
            if (!di_) return;
            status_  = false;
            command_ = 0u;
            bits_    = 0u;
            phase_   = Phase::kCommand;
            return;
        case Phase::kCommand:
            command_ = (command_ << 1) | (di_ ? 1u : 0u);
            if (++bits_ == kOpcodeBits + AddressBits()) Decode();
            return;
        case Phase::kReadData:
            if (out_bits_ == kDataBits) {
                word_     = static_cast<uint16_t>((word_ + 1u) % WordCount());
                out_word_ = Word(word_);
                out_bits_ = 0u;
            }
            do_ = ((out_word_ >> (kDataBits - 1u - out_bits_)) & 1u) != 0u;
            ++out_bits_;
            return;
        case Phase::kWriteData:
            data_ = static_cast<uint16_t>((data_ << 1) | (di_ ? 1u : 0u));
            if (++bits_ == kDataBits) FinishWrite();
            return;
        case Phase::kStandby:
        case Phase::kDone:
            return;
    }
}

void Eeprom93cxx::Decode() {
    const uint8_t  address_bits = AddressBits();
    const uint32_t opcode       = command_ >> address_bits;
    const uint32_t address      = command_ & ((1u << address_bits) - 1u);
    word_ = static_cast<uint16_t>(address % WordCount());
    LOG(Periph, "[EEPROM] %s: opcode %u address 0x%02X\n", PartName(), opcode, address);
    data_ = 0u;
    bits_ = 0u;
    phase_ = Phase::kDone;
    if (opcode == kOpcodeRead) {
        out_word_ = Word(word_);
        out_bits_ = 0u;
        do_       = false;
        phase_    = Phase::kReadData;
    } else if (opcode == kOpcodeWrite) {
        write_all_ = false;
        phase_     = Phase::kWriteData;
    } else if (opcode != kOpcodeSpecial) {
        if (!write_enabled_) return;
        Program(word_, kErasedWord);
        programmed_ = true;
    } else {
        const uint32_t special = address >> (address_bits - kSpecialBits);
        if (special == kSpecialWral) {
            write_all_ = true;
            phase_     = Phase::kWriteData;
        } else if (special == kSpecialEral) {
            if (!write_enabled_) return;
            for (uint16_t i = 0; i < WordCount(); ++i) Program(i, kErasedWord);
            programmed_ = true;
        } else {
            write_enabled_ = special != kSpecialEwds;
        }
    }
}

void Eeprom93cxx::FinishWrite() {
    phase_ = Phase::kDone;
    if (!write_enabled_) return;
    if (write_all_) {
        for (uint16_t i = 0; i < WordCount(); ++i) Program(i, data_);
    } else {
        Program(word_, data_);
    }
    programmed_ = true;
}

uint16_t Eeprom93cxx::Word(uint16_t index) const { return cerf::le::U16(cells_.data(), 2u * index); }

void Eeprom93cxx::Program(uint16_t index, uint16_t value) {
    cerf::le::Put16(cells_.data() + 2u * index, value);
    storage_.WriteAt(2u * index, cells_.data() + 2u * index, 2u);
}

void Eeprom93cxx::SaveState(StateWriter& w) const {
    w.Write("e93_phase", static_cast<uint8_t>(phase_));
    w.Write("e93_command", command_);
    w.Write("e93_bits", bits_);
    w.Write("e93_word", word_);
    w.Write("e93_out_word", out_word_);
    w.Write("e93_out_bits", out_bits_);
    w.Write("e93_data", data_);
    w.Write("e93_write_all", static_cast<uint8_t>(write_all_));
    w.Write("e93_write_enabled", static_cast<uint8_t>(write_enabled_));
    w.Write("e93_programmed", static_cast<uint8_t>(programmed_));
    w.Write("e93_status", static_cast<uint8_t>(status_));
    w.Write("e93_do", static_cast<uint8_t>(do_));
    w.Write("e93_cs", static_cast<uint8_t>(cs_));
    w.Write("e93_clk", static_cast<uint8_t>(clk_));
    w.Write("e93_di", static_cast<uint8_t>(di_));
}

void Eeprom93cxx::RestoreState(StateReader& r) {
    uint8_t v = 0;
    r.Read("e93_phase", v);
    phase_ = static_cast<Phase>(v);
    r.Read("e93_command", command_);
    r.Read("e93_bits", bits_);
    r.Read("e93_word", word_);
    r.Read("e93_out_word", out_word_);
    r.Read("e93_out_bits", out_bits_);
    r.Read("e93_data", data_);
    r.Read("e93_write_all", v);
    write_all_ = v != 0u;
    r.Read("e93_write_enabled", v);
    write_enabled_ = v != 0u;
    r.Read("e93_programmed", v);
    programmed_ = v != 0u;
    r.Read("e93_status", v);
    status_ = v != 0u;
    r.Read("e93_do", v);
    do_ = v != 0u;
    r.Read("e93_cs", v);
    cs_ = v != 0u;
    r.Read("e93_clk", v);
    clk_ = v != 0u;
    r.Read("e93_di", v);
    di_ = v != 0u;
}

}
