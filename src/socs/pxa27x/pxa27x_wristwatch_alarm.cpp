#include "pxa27x_wristwatch_alarm.h"

#include <algorithm>
#include <chrono>

namespace cerfcore {

namespace {

constexpr int64_t kSecondsPerDay = 86400;
constexpr int64_t kSearchDaysWithAnyYear = 8 * 366;

bool WeekOfMonthMatches(uint32_t wanted, uint32_t week) {
    if (wanted == 0u) return true;
    if (wanted == 6u || wanted == 7u)
        return week >= 1u && week <= 4u && (week + 1u) % 2u == wanted % 2u;
    return wanted == week;
}

}

int64_t Pxa27xWristwatchCalendar::EpochDay(int64_t seconds) {
    return std::chrono::floor<std::chrono::duration<int64_t, std::ratio<86400>>>(
        std::chrono::seconds{seconds}).count();
}

uint32_t Pxa27xWristwatchCalendar::DayOfWeek(int64_t day) const {
    const int64_t elapsed = (day - anchor_day) % 7;
    return static_cast<uint32_t>((static_cast<int64_t>(day_of_week) - 1 + elapsed + 7) % 7) + 1u;
}

uint32_t Pxa27xWristwatchCalendar::WeekOfMonth(uint32_t day) const {
    return week_tracks_date ? WeekOfMonthForDay(day) : held_week;
}

int64_t Pxa27xWristwatchAlarm::NextMatch(const Pxa27xWristwatchCalendar& calendar,
                                       int64_t after, int64_t through) const {
    using namespace std::chrono;
    if (through <= after) return kNoMatch;
    const uint32_t hour = (day >> 12) & 0x1Fu;
    const uint32_t minute = (day >> 6) & 0x3Fu;
    const uint32_t second = day & 0x3Fu;
    const uint32_t month_num = (year >> 5) & 0xFu;
    if (hour > 23u || minute > 59u || second > 59u || month_num > 12u) return kNoMatch;

    const int64_t time_of_day = hour * 3600u + minute * 60u + second;
    int64_t first_day = Pxa27xWristwatchCalendar::EpochDay(after - time_of_day) + 1;
    int64_t last_day = Pxa27xWristwatchCalendar::EpochDay(through - time_of_day);
    const int desired_year = static_cast<int>((year >> 9) & 0xFFFu);
    if (desired_year == 0) {
        last_day = std::min(last_day, first_day + kSearchDaysWithAnyYear);
    } else {
        const std::chrono::year target{desired_year};
        first_day = std::max<int64_t>(first_day, sys_days{target / January / 1}.time_since_epoch().count());
        last_day = std::min<int64_t>(last_day, sys_days{target / December / 31}.time_since_epoch().count());
    }

    const uint32_t dom = year & 0x1Fu;
    const uint32_t dow = (day >> 17) & 0x7u;
    const uint32_t wom = (day >> 20) & 0x7u;
    for (int64_t epoch_day = first_day; epoch_day <= last_day; ++epoch_day) {
        const year_month_day date{sys_days{days{epoch_day}}};
        if (month_num != 0u && month_num != unsigned{date.month()}) continue;
        const uint32_t date_dom = unsigned{date.day()};
        if (dom != 0u) {
            if (dom != date_dom) continue;
        } else {
            if (dow != 0u && dow != calendar.DayOfWeek(epoch_day)) continue;
            if (!WeekOfMonthMatches(wom, calendar.WeekOfMonth(date_dom))) continue;
        }
        return epoch_day * kSecondsPerDay + time_of_day;
    }
    return kNoMatch;
}

}
