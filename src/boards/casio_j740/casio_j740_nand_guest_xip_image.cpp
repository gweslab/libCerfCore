#include "../../boot/scanned_guest_xip_image.h"

#include "../../boot/rom_image_parse.h"
#include "../../peripherals/nec_upd89041/nec_upd89041_nand_ecc.h"
#include "../../peripherals/samsung_k9f2808u0b/samsung_k9f2808u0b_geometry.h"
#include "../page_table_builder.h"
#include "casio_j740_family_id.h"
#include "casio_j740_nand_partition.h"
#include "casio_j740_nand_store.h"
#include "casio_j740_nk_stream.h"
#include "casio_j740_spl_block_map.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/device_config.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/log.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <vector>

namespace cerfcore {

namespace {

namespace image_parse = cerf::rom_image_parse;
namespace nk_stream   = cerf::casio_j740_nk_stream;
namespace partition   = cerf::casio_j740_nand_partition;

constexpr char     kCantRun[]          = "Guest Additions can't run on this ROM";
constexpr uint32_t kSectorBytes        = partition::kSectorBytes;
constexpr uint32_t kSectorsPerBlock    = SmallPageNandStore::kPagesPerBlock;
constexpr uint32_t kNkPartition        = partition::kKernelPartition;
constexpr size_t   kRecordHeaderBytes  = image_parse::kB000FFSectionHeaderSize;
constexpr size_t   kRecordChecksumBack = 4u;

class CasioJ740NandGuestXipImage final : public ScannedGuestXipImage {
public:
    using ScannedGuestXipImage::ScannedGuestXipImage;

    bool ShouldRegister() override {
        return emu_.Get<DeviceConfig>().guest_additions &&
               emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    void OnReady() override {
        auto& store = emu_.Get<CasioJ740NandStore>().Store();
        CasioJ740SplBlockMap map(kSamsungK9f2808u0bGeometry.blocks,
                                 [&store](uint32_t page, uint8_t* dst) { store.ReadStoredPage(page, dst); });
        if (!LocatePartition(map)) return;
        packed_.resize(sectors_.size() * kSectorBytes);
        for (size_t s = 0; s < sectors_.size(); ++s) ReadSector(sectors_[s], packed_.data() + s * kSectorBytes);
        plain_   = std::memcmp(packed_.data(), image_parse::kB000FFSignature, sizeof(image_parse::kB000FFSignature)) == 0;
        logical_ = plain_ ? packed_ : nk_stream::Decode(packed_);
        uint32_t entry_va = 0;
        if (!image_parse::AssembleB000FFFlat(logical_, flat_, base_va_, entry_va, records_) || entry_va == 0) {
            LOG(GuestAdditions, "BE-300 NK: partition %u holds no complete B000FF stream\n", kNkPartition);
            return;
        }
        logical_.resize(records_.back().data_off + records_.back().size + kRecordHeaderBytes);
        base_pa_ = emu_.Get<PageTableBuilder>().VaToPa(base_va_);
        LOG(GuestAdditions, "BE-300 NK: %s stream, %zu B000FF records at 0x%08X\n", plain_ ? "plain" : "compressed",
            records_.size(), base_va_);
        if (!ScanForVictim("BE-300 NK", base_va_)) return;
        store.SetBuilder([this] { Publish(); });
    }

    uint32_t ReadWord(uint32_t pa) override {
        return InFlat(pa, 4u) ? cerf::le::U32(flat_.data(), pa - base_pa_) : GuestXipImage::ReadWord(pa);
    }

    uint16_t ReadHalf(uint32_t pa) override {
        return InFlat(pa, 2u) ? cerf::le::U16(flat_.data(), pa - base_pa_) : GuestXipImage::ReadHalf(pa);
    }

    uint8_t ReadByte(uint32_t pa) override {
        return InFlat(pa, 1u) ? flat_[pa - base_pa_] : GuestXipImage::ReadByte(pa);
    }

    void Patch(uint32_t pa, std::span<const uint8_t> bytes) override {
        if (!InFlat(pa, uint32_t(bytes.size()))) {
            PatchRam(pa, bytes);
            return;
        }
        for (size_t k = 0; k < bytes.size(); ++k) PatchByte(pa - base_pa_ + uint32_t(k), bytes[k]);
    }

protected:
    std::span<const uint8_t> ScannedBytes() override { return flat_; }

private:
    bool InFlat(uint32_t pa, uint32_t length) const {
        return pa >= base_pa_ && uint64_t(pa - base_pa_) + length <= flat_.size();
    }

    void ReadSector(uint32_t page, uint8_t* dst) {
        uint8_t bytes[SmallPageNandStore::kPageBytes];
        emu_.Get<CasioJ740NandStore>().Store().ReadStoredPage(page, bytes);
        std::memcpy(dst, bytes, kSectorBytes);
    }

    bool LocatePartition(CasioJ740SplBlockMap& map) {
        const uint32_t table_block = map.Physical(0u, 0u);
        if (table_block == CasioJ740SplBlockMap::kNoBlock) {
            LOG(GuestAdditions, "BE-300 NK: the NAND holds no partition table block\n");
            return false;
        }
        uint8_t table[kSectorBytes];
        ReadSector(table_block * kSectorsPerBlock, table);
        uint32_t start = 0;
        uint32_t count = 0;
        if (!partition::Find(table, kNkPartition, start, count)) {
            LOG(GuestAdditions, "BE-300 NK: partition %u is not defined or holds no sectors\n", kNkPartition);
            return false;
        }
        for (uint64_t s = start; s < uint64_t(start) + count; ++s) {
            const uint32_t logical = uint32_t(s / kSectorsPerBlock);
            const uint32_t offset  = uint32_t(s % kSectorsPerBlock);
            const uint32_t block   = map.Physical(logical, offset);
            if (block == CasioJ740SplBlockMap::kNoBlock) {
                LOG(GuestAdditions, "BE-300 NK: logical block %u of partition %u has no NAND block\n", logical,
                    kNkPartition);
                return false;
            }
            sectors_.push_back(block * kSectorsPerBlock + offset);
        }
        return true;
    }

    void PatchByte(uint32_t flat_off, uint8_t value) {
        const uint32_t va = base_va_ + flat_off;
        const auto     it = std::find_if(records_.rbegin(), records_.rend(), [va](const B000FFSection& r) {
            return va >= r.base && va - r.base < r.size;
        });
        if (it == records_.rend()) {
            LOG(GuestAdditions, "BE-300 NK: patch at VA 0x%08X lies outside every B000FF record\n", va);
            emu_.Get<Fatal>().UserError(kCantRun);
        }
        uint8_t& at = logical_[it->data_off + (va - it->base)];
        checksum_delta_[size_t(records_.rend() - it) - 1u] += uint32_t(value) - uint32_t(at);
        at              = value;
        flat_[flat_off] = value;
    }

    void Publish() {
        for (const auto& [index, delta] : checksum_delta_) {
            uint8_t* field = logical_.data() + records_[index].data_off - kRecordChecksumBack;
            cerf::le::Put32(field, cerf::le::U32(field, 0) + delta);
        }
        const std::vector<uint8_t> stream = plain_ ? logical_ : nk_stream::Encode(logical_);
        if (stream.size() > packed_.size()) {
            LOG(GuestAdditions, "BE-300 NK: the injected stream takes 0x%zX bytes; partition %u holds 0x%zX\n",
                stream.size(), kNkPartition, packed_.size());
            emu_.Get<Fatal>().UserError(kCantRun);
        }
        auto&    store    = emu_.Get<CasioJ740NandStore>().Store();
        uint32_t overlaid = 0;
        for (size_t s = 0; s * kSectorBytes < stream.size(); ++s) {
            uint8_t sector[kSectorBytes];
            std::memcpy(sector, packed_.data() + s * kSectorBytes, kSectorBytes);
            const size_t n = std::min<size_t>(kSectorBytes, stream.size() - s * kSectorBytes);
            std::memcpy(sector, stream.data() + s * kSectorBytes, n);
            if (std::memcmp(sector, packed_.data() + s * kSectorBytes, kSectorBytes) == 0) continue;
            uint8_t page[SmallPageNandStore::kPageBytes];
            store.ReadStoredPage(sectors_[s], page);
            std::memcpy(page, sector, kSectorBytes);
            NecUpd89041NandEcc::Parity(page, page + NecUpd89041NandEcc::kCoveredBytes);
            store.Set(sectors_[s], page);
            ++overlaid;
        }
        LOG(GuestAdditions, "BE-300 NK: %s stream rewritten in 0x%zX of 0x%zX bytes, %u NAND page(s) overlaid\n",
            plain_ ? "plain" : "compressed", stream.size(), packed_.size(), overlaid);
    }

    std::vector<uint32_t>      sectors_;
    std::vector<uint8_t>       packed_;
    std::vector<uint8_t>       logical_;
    std::vector<uint8_t>       flat_;
    std::vector<B000FFSection> records_;
    std::map<size_t, uint32_t> checksum_delta_;
    uint32_t                   base_va_ = 0;
    uint32_t                   base_pa_ = 0;
    bool                       plain_   = false;
};

}

REGISTER_SERVICE_AS(CasioJ740NandGuestXipImage, GuestXipImage);

}
