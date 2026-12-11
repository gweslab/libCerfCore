#include "../src/socs/pxa27x/pxa27x_wristwatch_alarm.h"

#include <chrono>
#include <cstdio>

namespace {

using namespace std::chrono;
using cerfcore::Pxa27xWristwatchAlarm;
using cerfcore::Pxa27xWristwatchCalendar;

int64_t At(year_month_day date, hours hour = hours{0}) {
    return sys_seconds{sys_days{date} + hour}.time_since_epoch().count();
}

void Check(bool condition, const char* name, int& failures) {
    if (condition) return;
    std::printf("FAIL %s\n", name);
    ++failures;
}

}

int main() {
    int failures = 0;
    const Pxa27xWristwatchCalendar calendar{
        .day_of_week = 7,
        .anchor_day = Pxa27xWristwatchCalendar::EpochDay(At(2000y / January / 1)),
    };
    const Pxa27xWristwatchAlarm daily;
    const int64_t midnight = At(2006y / April / 1);
    const int64_t next_midnight = At(2006y / April / 2);
    Check(daily.NextMatch(calendar, midnight, midnight + 1) == Pxa27xWristwatchAlarm::kNoMatch,
          "exclude an already elapsed match", failures);
    Check(daily.NextMatch(calendar, midnight, next_midnight) == next_midnight,
          "zero fields match at the next midnight", failures);

    const Pxa27xWristwatchAlarm setup_alarm{.day = 0x00222000u, .year = 0x000FAC82u};
    const int64_t programmed = At(2006y / April / 2, 2h);
    Check(setup_alarm.NextMatch(calendar, midnight, programmed) == programmed,
          "date overrides week of month", failures);
    Check(setup_alarm.NextMatch(calendar, programmed, Pxa27xWristwatchAlarm::kNoMatch)
              == Pxa27xWristwatchAlarm::kNoMatch,
          "an absolute alarm happens once", failures);

    const Pxa27xWristwatchAlarm leap_day{.year = (2u << 5) | 29u};
    const int64_t expected_leap_day = At(2104y / February / 29);
    Check(leap_day.NextMatch(calendar, At(2096y / March / 1), Pxa27xWristwatchAlarm::kNoMatch)
              == expected_leap_day,
          "skip non-leap years", failures);

    const Pxa27xWristwatchAlarm odd_saturday{.day = (6u << 20) | (7u << 17)};
    const int64_t third_saturday = At(2000y / January / 15);
    Check(odd_saturday.NextMatch(calendar, At(2000y / January / 1), third_saturday) == third_saturday,
          "WOM 6 matches first and third weeks", failures);

    return failures == 0 ? 0 : 1;
}
