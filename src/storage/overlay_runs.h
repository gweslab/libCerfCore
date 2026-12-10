#pragma once

#include <cstdint>
#include <utility>
#include <vector>

namespace cerfcore {

class StateReader;
class StateWriter;

namespace cerf::overlay_runs {

struct Fields {
    const char* count;
    const char* offset;
    const char* length;
};

using Runs = std::vector<std::pair<uint32_t, uint32_t>>;

void Save(StateWriter& w, const Fields& fields, const std::vector<uint32_t>& ascending_offsets);
Runs Load(StateReader& r, const Fields& fields);
bool Covers(const Runs& runs, size_t& cursor, uint32_t offset);

}

}
