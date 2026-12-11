#pragma once

#include <cstdint>
#include <limits>

namespace cerfcore {

struct Pxa27xWristwatchCalendar {
    static int64_t EpochDay(int64_t seconds);
    static uint32_t WeekOfMonthForDay(uint32_t day) { return (day + 6u) / 7u; }

    uint32_t DayOfWeek(int64_t day) const;
    uint32_t WeekOfMonth(uint32_t day) const;

    uint32_t day_of_week = 7;
    int64_t anchor_day = 0;
    uint32_t held_week = 1;
    bool week_tracks_date = true;
};

struct Pxa27xWristwatchAlarm {
    static constexpr int64_t kNoMatch = std::numeric_limits<int64_t>::max();

    int64_t NextMatch(const Pxa27xWristwatchCalendar& calendar, int64_t after, int64_t through) const;

    uint32_t day = 0;
    uint32_t year = 0;
    uint32_t year_shadow = 0;
    uint8_t year_pending = 0;
};

}
