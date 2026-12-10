#pragma once

#include <string_view>
#include <utility>

namespace cerfcore {

inline constexpr std::pair<std::string_view, bool> kPinLevelValues[] = {
    {"low", false},
    {"high", true},
};

}
