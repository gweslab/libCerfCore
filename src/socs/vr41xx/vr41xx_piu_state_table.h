#pragma once

#include <cstdint>

namespace cerfcore {

namespace cerf_vr41xx_piu_detail {

enum class Vr41xxPiuPower : uint8_t { kGated, kUngated };

uint16_t StateAfterCntWrite(uint16_t state, uint16_t old_cfg, uint16_t new_cfg, uint16_t ascn,
                            Vr41xxPiuPower power);

bool PenChangeDetected(uint16_t state, bool pen_down);

bool CntWriteProhibited(uint16_t state, uint16_t old_cfg, uint16_t new_cfg);

bool IntervalScanStopped(uint16_t state, uint16_t old_cfg, uint16_t new_cfg);

void EnterStandby(uint16_t& state, uint16_t& cfg);

bool StopAfterScan(uint16_t& state, uint16_t& cfg);

bool ScanKeptInState(uint16_t scan_kind, uint16_t state);

uint16_t DetectingState(uint16_t state, uint16_t scan_kind);

}

}
