#pragma once

#include "../../storage/storage_image_file.h"
#include <cerfcore/core/service.h>

#include <array>
#include <cstdint>
#include <string>

namespace cerfcore {

class StateWriter;
class StateReader;

class Eeprom93cxx : public Service {
public:
    explicit Eeprom93cxx(CerfEmulator& emu);

    void OnReady() final;

    void SetCs(bool level);
    void SetClk(bool level);
    void SetDi(bool level) { di_ = level; }

    bool Clk() const { return clk_; }
    bool DoDriven() const;
    bool Do() const;

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

protected:
    virtual uint8_t     AddressBits() const = 0;
    virtual uint16_t    WordCount() const   = 0;
    virtual const char* PartName() const    = 0;
    virtual std::string StoragePath() const = 0;

private:
    enum class Phase : uint8_t { kStandby, kStart, kCommand, kReadData, kWriteData, kDone };

    static constexpr uint16_t kMaxWords   = 256u;
    static constexpr uint16_t kErasedWord = 0xFFFFu;

    void     PowerOn();
    void     ClockRise();
    void     Decode();
    void     FinishWrite();
    uint16_t Word(uint16_t index) const;
    void     Program(uint16_t index, uint16_t value);

    StorageImageFile                    storage_;
    std::array<uint8_t, 2u * kMaxWords> cells_{};

    Phase    phase_         = Phase::kStandby;
    uint32_t command_       = 0u;
    uint8_t  bits_          = 0u;
    uint16_t word_          = 0u;
    uint16_t out_word_      = 0u;
    uint8_t  out_bits_      = 0u;
    uint16_t data_          = 0u;
    bool     write_all_     = false;
    bool     write_enabled_ = false;
    bool     programmed_    = false;
    bool     status_        = false;
    bool     do_            = false;
    bool     cs_            = false;
    bool     clk_           = false;
    bool     di_            = false;
};

}
