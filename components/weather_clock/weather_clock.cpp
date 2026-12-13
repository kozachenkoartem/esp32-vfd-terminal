#include "weather_clock.hpp"

#include <cstdio>
#include <ctime>
#include <limits>

namespace weather {
namespace {
constexpr int64_t kMaxSeconds = 4102444799LL;
constexpr int64_t kMsPerSecond = 1000;

bool is_next_date(const tm& current, const tm& next)
{
    static constexpr int lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int year = current.tm_year + 1900;
    int month = current.tm_mon;
    int day = current.tm_mday + 1;
    if (month < 0 || month >= 12) return false;
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    if (day > lengths[month] + (month == 1 && leap ? 1 : 0)) {
        day = 1;
        if (++month == 12) { month = 0; ++year; }
    }
    return next.tm_year + 1900 == year && next.tm_mon == month && next.tm_mday == day;
}
}

TimeContext make_time_context(const std::optional<int64_t>& utc_ms, uint64_t monotonic_ms,
                              bool timezone_pair_configured)
{
    TimeContext result;
    result.monotonic_ms = monotonic_ms;
    if (!utc_ms || *utc_ms < 0 || *utc_ms / kMsPerSecond > kMaxSeconds) return result;
    result.trusted = true;
    result.utc_seconds = *utc_ms / kMsPerSecond;
    if (!timezone_pair_configured) return result;
    const time_t now = static_cast<time_t>(result.utc_seconds);
    struct tm local{};
    if (!localtime_r(&now, &local)) return result;
    char date[16];
    if (std::snprintf(date, sizeof(date), "%04d-%02d-%02d", local.tm_year + 1900,
                      local.tm_mon + 1, local.tm_mday) != 10) return result;

    // Полдень следующего дня нужен только для определения календарной даты.
    struct tm tomorrow = local;
    ++tomorrow.tm_mday;
    tomorrow.tm_hour = 12; tomorrow.tm_min = 0; tomorrow.tm_sec = 0; tomorrow.tm_isdst = -1;
    const time_t noon = mktime(&tomorrow);
    struct tm target{};
    if (noon == static_cast<time_t>(-1) || !localtime_r(&noon, &target) || !is_next_date(local, target)) return result;
    time_t earliest = std::numeric_limits<time_t>::max();
    for (const int isdst : {-1, 0, 1}) {
        struct tm midnight = target;
        midnight.tm_hour = 0; midnight.tm_min = 0; midnight.tm_sec = 0; midnight.tm_isdst = isdst;
        const time_t candidate = mktime(&midnight);
        struct tm actual{};
        if (candidate == static_cast<time_t>(-1) || !localtime_r(&candidate, &actual)) continue;
        if (actual.tm_year == target.tm_year && actual.tm_mon == target.tm_mon &&
            actual.tm_mday == target.tm_mday && actual.tm_hour == 0 && actual.tm_min == 0 && actual.tm_sec == 0 &&
            candidate > now && candidate < earliest) earliest = candidate;
    }
    if (earliest == std::numeric_limits<time_t>::max() || earliest < 0 || earliest > kMaxSeconds) return result;
    result.local_date = date;
    result.next_local_midnight = static_cast<int64_t>(earliest);
    result.timezone_verified = true;
    return result;
}
}
