#pragma once

#include <cstdint>

namespace cerfcore::doc_g4_register {

inline constexpr uint32_t kFlashArea = 0x0800;
inline constexpr uint32_t kDataEnd = 0x101E;
inline constexpr uint32_t kFlashSequence = 0x1032;
inline constexpr uint32_t kFlashCommand = 0x1034;
inline constexpr uint32_t kFlashAddress = 0x1036;
inline constexpr uint32_t kEccReadControl = 0x1040;
inline constexpr uint32_t kEccConfiguration = 0x1042;
inline constexpr uint32_t kReadLatch = 0x1050;

}
