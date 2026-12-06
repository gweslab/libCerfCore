#include <cerfcore/peripherals/peripheral_base.h>

#include "../../core/board_parts.h"
#include "../floating_bus.h"
#include "../peripheral_dispatcher.h"
#include "doc_g4_nand_factory.h"
#include "doc_g4_nand_controller.h"
#include "doc_g4_nand_registers.h"
#include "msystems_diskonchip_g4_part_id.h"
#include <cerfcore/boot/guest_cold_boot.h>
#include <cerfcore/boot/rom_parser_service.h>
#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/cerf_paths.h>
#include <cerfcore/core/device_config.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/host_file_bytes.h>
#include <cerfcore/core/log.h>
#include <cerfcore/platform/host_file.h>
#include <cerfcore/state/state_stream.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace cerfcore {

namespace {

using namespace doc_g4_register;

constexpr uint32_t kWindowSize = 0x2000;
constexpr uint32_t kBootBlockAlias = 0x1800;
constexpr uint32_t kChipId = 0x1000;
constexpr uint32_t kTest = 0x1004;
constexpr uint32_t kEndianControl = 0x1008;
constexpr uint32_t kDeviceSelect = 0x100A;
constexpr uint32_t kControl = 0x100C;
constexpr uint32_t kConfiguration = 0x100E;
constexpr uint32_t kInterruptControl = 0x1010;
constexpr uint32_t kOutputControl = 0x1014;
constexpr uint32_t kMultiBurstControl = 0x101C;
constexpr uint32_t kNandInitControl = 0x1022;
constexpr uint32_t kVirtualRamStatus = 0x1024;
constexpr uint32_t kFlashControl = 0x1038;
constexpr uint32_t kNop = 0x103E;
constexpr uint32_t kProtectionStatus = 0x1056;
constexpr uint32_t kProtectedArea0Start = 0x1060;
constexpr uint32_t kProtectedArea0End = 0x1062;
constexpr uint32_t kProtectedArea1Start = 0x1064;
constexpr uint32_t kProtectedArea1End = 0x1066;
constexpr uint32_t kProtectedArea0Status = 0x106C;
constexpr uint32_t kProtectedArea1Status = 0x106E;
constexpr uint32_t kBootStatus = 0x1070;
constexpr uint32_t kControlConfirm = 0x1072;
constexpr uint32_t kChipIdInverse = 0x1074;
constexpr uint32_t kDmaControl0 = 0x1078;
constexpr uint32_t kDmaControl1 = 0x107A;
constexpr uint32_t kDpdControl = 0x107C;
constexpr uint8_t kOutputControlReset = 0x01;
constexpr uint8_t kOutputControlMask = 0x07;
constexpr uint16_t kNativeByteOrder = 0;
constexpr uint16_t kInterruptsDisabled = 0;
constexpr uint16_t kDmaControlReset = 0;
constexpr uint16_t kMultiBurstDisabled = 0;
constexpr uint8_t kInterface16Bit = 0x80;
constexpr uint8_t kConfigurationMaxId = 0x30;
constexpr uint8_t kVirtualRamDisable = 0x08;
constexpr uint8_t kDpdInputDisabled = 0;
constexpr uint8_t kDpdReady = 0x80;
constexpr uint8_t kProtectionLockPinHigh = 0x04;
constexpr uint32_t kDpdWakeOffset = 0x1FFF;
constexpr uint8_t kDpdWakeReads = 12;
constexpr uint8_t kDeviceIdMask = 0x03;
constexpr uint8_t kConnectedDeviceId = 0;
constexpr uint8_t kFlashControlEnable = 0x50;
constexpr uint8_t kFlashChipEnable = 0x10;
constexpr uint8_t kFlashReady = 0x01;
constexpr uint8_t kNandInitControlMask = 0x80;
constexpr uint16_t kIdValue = 0x0400;
constexpr uint8_t kVirtualRamSupported = 0x80;
constexpr uint32_t kEmptyLatch = 0x10000;

enum class ModeRequest : uint8_t {
    None = 0,
    Reset = 4,
    Normal = 5,
    DeepPowerDown = 6,
};

class MsystemsDocG4 : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override {
        return emu_.Get<BoardParts>().Has(PartId::MsystemsDiskonchipG4);
    }

    void OnReady() override {
        const auto& parser = emu_.Get<RomParserService>();
        if (parser.Ok()) boot_block_ = parser.Primary().asus_galaxy_ipl;
        OpenRawNand(parser);
        emu_.Get<GuestColdBoot>().RegisterReplay([this] { ResetForOsEntry(); });
        emu_.Get<PeripheralDispatcher>().Register(this);
    }

    uint32_t MmioBase() const override { return 0; }
    uint32_t MmioSize() const override { return kWindowSize; }

    uint8_t ReadByte(uint32_t addr) override {
        return static_cast<uint8_t>(Read("ReadByte", addr, 1));
    }

    uint16_t ReadHalf(uint32_t addr) override {
        return static_cast<uint16_t>(Read("ReadHalf", addr, 2));
    }

    uint32_t ReadWord(uint32_t addr) override {
        return Read("ReadWord", addr, 4);
    }

    void WriteByte(uint32_t addr, uint8_t value) override {
        Write("WriteByte", addr, value, 1);
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        Write("WriteHalf", addr, value, 2);
    }

    void WriteWord(uint32_t addr, uint32_t value) override {
        if (power_down_reads_remaining_ != 0) return;
        if (device_select_ == kConnectedDeviceId && nand_.WriteProgramData(addr - MmioBase(), value, 4)) return;
        HaltUnsupportedAccess("WriteWord", addr, value);
    }

    void SaveState(StateWriter& w) override {
        w.Write<uint8_t>("normal_mode", normal_mode_ ? 1 : 0);
        w.Write("mode_request", mode_request_);
        w.Write("power_down_reads_remaining", power_down_reads_remaining_);
        w.Write("test", test_);
        w.Write("read_latch", read_latch_);
        w.Write("device_select", device_select_);
        w.Write("flash_control", flash_control_);
        w.Write("nand_init_control", nand_init_control_);
        nand_.SaveState(w);
    }

    void RestoreState(StateReader& r) override {
        uint8_t normal_mode = 1;
        r.Read("normal_mode", normal_mode);
        normal_mode_ = normal_mode != 0;
        r.Read("mode_request", mode_request_);
        r.Read("power_down_reads_remaining", power_down_reads_remaining_);
        r.Read("test", test_);
        r.Read("read_latch", read_latch_);
        r.Read("device_select", device_select_);
        r.Read("flash_control", flash_control_);
        r.Read("nand_init_control", nand_init_control_);
        nand_.RestoreState(r);
    }

private:
    void OpenRawNand(const RomParserService& parser) {
        const auto& cfg = emu_.Get<DeviceConfig>();
        const auto path = ResolveDeviceFile(cfg.device_name, cfg.storage_nand);
        if (!host_platform::HostPathExists(path)) {
            auto* factory = emu_.TryGet<DocG4NandFactory>();
            if (!factory || !parser.Ok()) return;
            if (!factory->BuildImage(parser.Primary().container_storage, raw_nand_)
                || !nand_.SetRawImage(raw_nand_)) {
                emu_.Get<Fatal>().Die("DiskOnChip G4: unsupported factory flash layout in the ROM package");
            }
            LOG(SocNand, "DiskOnChip G4: initialized flash from the ROM package\n");
            return;
        }
        uint64_t size = 0;
        if (!host_platform::HostRegularFileSize(path, size) || size != DocG4NandRead::kRawImageBytes
            || !TryReadHostFileBytes(path, raw_nand_) || !nand_.SetRawImage(raw_nand_)) {
            emu_.Get<Fatal>().Die("DiskOnChip G4: cannot load 128 MiB NAND with 16 spare bytes per sector from '%s'",
                                 path.c_str());
        }
        LOG(SocNand, "DiskOnChip G4: loaded raw NAND image '%s'\n", path.c_str());
    }

    bool CanPowerDown() const {
        return flash_control_ == 0 && nand_.Quiescent();
    }

    void ResetForOsEntry() {
        normal_mode_ = true;
        mode_request_ = ModeRequest::None;
        power_down_reads_remaining_ = 0;
        test_ = 0;
        read_latch_ = kEmptyLatch;
        device_select_ = kConnectedDeviceId;
        flash_control_ = 0;
        nand_init_control_ = 0;
        nand_.ResetController();
    }

    uint16_t LatchRead(uint16_t value) {
        read_latch_ = value;
        return value;
    }

    uint32_t ReadFloatingBus(const char* tag, uint32_t addr, size_t width) {
        switch (width) {
            case 1: return floating_bus_.Read8(tag, addr);
            case 2: return floating_bus_.Read16(tag, addr);
            default: return floating_bus_.Read32(tag, addr);
        }
    }

    uint32_t Read(const char* operation, uint32_t addr, size_t width) {
        const uint32_t offset = addr - MmioBase();
        if (power_down_reads_remaining_ != 0) {
            // ASUS's 16-bit host wakes the chip with a train of reads of the
            // low programmable boot block alias. The last byte is also a
            // wake address on the standard DiskOnChip interface.
            if ((width == 2 && offset == 0) || (width == 1 && offset == kDpdWakeOffset)) {
                --power_down_reads_remaining_;
            }
            return ReadFloatingBus("DiskOnChip G4 asleep", addr, width);
        }
        if (offset < kFlashArea || offset >= kBootBlockAlias) {
            const uint32_t index = offset >= kBootBlockAlias ? offset - kBootBlockAlias : offset;
            if (index + width > boot_block_.size()) {
                HaltUnsupportedAccess(operation, addr, 0);
            }
            return static_cast<uint32_t>(cerf::le::UN(boot_block_.data() + index, width));
        }

        mode_request_ = ModeRequest::None;
        if (device_select_ != kConnectedDeviceId && offset + width <= kBootBlockAlias) {
            return ReadFloatingBus("DiskOnChip G4", addr, width);
        }
        if (!normal_mode_ && offset + width <= kBootBlockAlias) return 0;
        if (offset == kTest && width <= 2) return LatchRead(test_);
        if (offset == kDeviceSelect && width <= 2) return device_select_;
        if (offset == kConfiguration && width <= 2) return kInterface16Bit;
        if (offset == kOutputControl && width <= 2) return kOutputControlReset;
        if (width <= 2) {
            switch (offset) {
                case kProtectionStatus: return kProtectionLockPinHigh;
                case kProtectedArea0Start:
                case kProtectedArea0End:
                case kProtectedArea1Start:
                case kProtectedArea1End:
                case kProtectedArea0Status:
                case kProtectedArea1Status: return 0;
            }
        }
        if (offset == kDpdControl && width <= 2) {
            return kDpdInputDisabled | (CanPowerDown() ? kDpdReady : 0);
        }
        if (offset == kNandInitControl && width <= 2 && flash_control_ == kFlashControlEnable) {
            return nand_init_control_;
        }
        if (offset == kVirtualRamStatus && width <= 2) return kVirtualRamSupported;
        if (offset == kFlashControl && width <= 2 && nand_.Ready()) {
            return (flash_control_ & kFlashChipEnable) | kFlashReady;
        }
        if (const auto value = nand_.Read(offset, width, flash_control_ == kFlashControlEnable)) return *value;
        if (offset == kReadLatch && width == 2 && nand_.UsesDataLatch())
            HaltUnsupportedAccess(operation, addr, 0);
        if (offset == kBootStatus && width <= 2 && !boot_block_.empty()
            && flash_control_ == kFlashControlEnable) return 0;
        if (width == 2) {
            switch (offset) {
                case kEndianControl:
                    return LatchRead(kNativeByteOrder);
                case kInterruptControl:
                    return LatchRead(kInterruptsDisabled);
                case kDmaControl0:
                case kDmaControl1:
                    return LatchRead(kDmaControlReset);
                case kMultiBurstControl:
                    return LatchRead(kMultiBurstDisabled);
                case kChipId:
                    return LatchRead(kIdValue);
                case kChipIdInverse:
                    return LatchRead(static_cast<uint16_t>(~kIdValue));
                case kReadLatch:
                    if (read_latch_ != kEmptyLatch) return read_latch_;
                    break;
            }
        }
        HaltUnsupportedAccess(operation, addr, 0);
    }

    void Write(const char* operation, uint32_t addr, uint16_t value, uint32_t width) {
        if (power_down_reads_remaining_ != 0) return;
        const auto pending = std::exchange(mode_request_, ModeRequest::None);
        const uint32_t offset = addr - MmioBase();
        const auto low = static_cast<uint8_t>(value);
        if (offset == kDeviceSelect) {
            if (normal_mode_) device_select_ = low & kDeviceIdMask;
            return;
        }
        if (device_select_ != kConnectedDeviceId && offset >= kFlashArea
            && offset + width <= kBootBlockAlias) {
            floating_bus_.Write("DiskOnChip G4", width * 8, addr);
            return;
        }
        if (device_select_ == kConnectedDeviceId && nand_.WriteProgramData(offset, value, width)) return;
        switch (offset) {
            case kControl:
                if (value == uint8_t(ModeRequest::DeepPowerDown) && normal_mode_ && CanPowerDown()) {
                    mode_request_ = ModeRequest::DeepPowerDown;
                    return;
                }
                if (low == uint8_t(ModeRequest::Reset) || low == uint8_t(ModeRequest::Normal)) {
                    mode_request_ = static_cast<ModeRequest>(low);
                    return;
                }
                break;
            case kControlConfirm:
                if (pending != ModeRequest::None && low == static_cast<uint8_t>(~uint8_t(pending))) {
                    if (pending == ModeRequest::DeepPowerDown) {
                        power_down_reads_remaining_ = kDpdWakeReads;
                        return;
                    }
                    normal_mode_ = pending == ModeRequest::Normal;
                    if (!normal_mode_) {
                        test_ = 0;
                        read_latch_ = kEmptyLatch;
                        flash_control_ = 0;
                        nand_init_control_ = 0;
                        nand_.ResetController();
                    }
                }
                return;
            case kNop:
                return;
            case kTest:
                if (normal_mode_) test_ = low;
                return;
            case kConfiguration:
                if ((low & kConfigurationMaxId) == kConnectedDeviceId) return;
                break;
            case kVirtualRamStatus:
                if ((low & kVirtualRamDisable) == 0) return;
                break;
            case kEndianControl:
                if (!normal_mode_ || (width == 2 && value == kNativeByteOrder)) return;
                break;
            case kInterruptControl:
                if (!normal_mode_ || (width == 2 && value == kInterruptsDisabled)) return;
                break;
            case kDmaControl0:
            case kDmaControl1:
                if (!normal_mode_ || (width == 2 && value == kDmaControlReset)) return;
                break;
            case kOutputControl:
                if (!normal_mode_ || (low & kOutputControlMask) == kOutputControlReset) return;
                break;
            case kMultiBurstControl:
                if (!normal_mode_ || (width == 2 && value == kMultiBurstDisabled)) return;
                break;
            case kFlashControl:
                if (!normal_mode_) return;
                if (low == kFlashControlEnable) {
                    flash_control_ = low;
                    return;
                }
                if (nand_.Quiescent() && (value & ~kFlashReady) == 0) {
                    flash_control_ = 0;
                    nand_.ResetSequence();
                    return;
                }
                break;
            case kNandInitControl:
                if (!normal_mode_) return;
                if (flash_control_ == kFlashControlEnable && (value & ~kNandInitControlMask) == 0) {
                    nand_init_control_ = low;
                    return;
                }
                break;
            case kFlashSequence:
            case kFlashCommand:
            case kFlashAddress:
            case kEccConfiguration:
            case kEccReadControl:
            case kDataEnd:
                if (!normal_mode_ || nand_.Write(offset, value, width, flash_control_ == kFlashControlEnable)) return;
                break;
            case kDpdControl:
                if (!normal_mode_ || (value & ~kDpdReady) == kDpdInputDisabled) return;
                break;
            default:
                if (!normal_mode_ && offset >= kFlashArea && offset < kBootBlockAlias) return;
                break;
        }
        HaltUnsupportedAccess(operation, addr, value);
    }

    std::span<const uint8_t> boot_block_;
    bool normal_mode_ = true;
    ModeRequest mode_request_ = ModeRequest::None;
    uint8_t power_down_reads_remaining_ = 0;
    uint8_t test_ = 0;
    uint32_t read_latch_ = kEmptyLatch;
    uint8_t device_select_ = kConnectedDeviceId;
    uint8_t flash_control_ = 0;
    uint8_t nand_init_control_ = 0;
    std::vector<uint8_t> raw_nand_;
    DocG4NandController nand_;
    FloatingBus floating_bus_;
};

}

REGISTER_SERVICE(MsystemsDocG4);

}
