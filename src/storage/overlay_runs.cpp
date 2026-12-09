#include "overlay_runs.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore::cerf::overlay_runs {

void Save(StateWriter& w, const Fields& fields, const std::vector<uint32_t>& ascending_offsets) {
    Runs runs;
    for (uint32_t offset : ascending_offsets) {
        if (!runs.empty() && runs.back().first + runs.back().second == offset)
            ++runs.back().second;
        else
            runs.push_back({offset, 1u});
    }
    w.Write<uint64_t>(fields.count, runs.size());
    for (const auto& [offset, length] : runs) {
        w.Write(fields.offset, offset);
        w.Write(fields.length, length);
    }
}

Runs Load(StateReader& r, const Fields& fields) {
    uint64_t count = 0;
    r.Read(fields.count, count);
    Runs runs;
    for (uint64_t i = 0; i < count; ++i) {
        uint32_t offset = 0, length = 0;
        r.Read(fields.offset, offset);
        r.Read(fields.length, length);
        runs.push_back({offset, length});
    }
    return runs;
}

bool Covers(const Runs& runs, size_t& cursor, uint32_t offset) {
    while (cursor < runs.size() && uint64_t(runs[cursor].first) + runs[cursor].second <= offset) ++cursor;
    return cursor < runs.size() && runs[cursor].first <= offset;
}

}
