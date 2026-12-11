#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace cerfcore {

using DocG4BchParity = std::array<uint8_t, 7>;

DocG4BchParity ComputeDocG4BchParity(std::span<const uint8_t> data);

}
