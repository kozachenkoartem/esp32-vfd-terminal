#include "weather_clock.hpp"

#include <cassert>
#include <cstdlib>
#include <ctime>

int main()
{
    assert(!weather::make_time_context(std::nullopt, 17, true).trusted);
    assert(setenv("TZ", "UTC0", 1) == 0); tzset();
    auto unknown_zone = weather::make_time_context(1894708860000LL, 123, false);
    assert(unknown_zone.trusted && !unknown_zone.timezone_verified && unknown_zone.monotonic_ms == 123);
    auto utc = weather::make_time_context(1894708860000LL, 123, true);
    assert(utc.trusted && utc.timezone_verified && utc.local_date == "2030-01-15");
    assert(utc.next_local_midnight == 1894752000);

    assert(setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1) == 0); tzset();
    auto spring = weather::make_time_context(1774738800000LL, 0, true);
    assert(spring.local_date == "2026-03-29" && spring.next_local_midnight == 1774821600);
    auto autumn = weather::make_time_context(1792879200000LL, 0, true);
    assert(autumn.local_date == "2026-10-25" && autumn.next_local_midnight == 1792969200);
    assert(!weather::make_time_context(-1, 0, true).trusted);
    return 0;
}
