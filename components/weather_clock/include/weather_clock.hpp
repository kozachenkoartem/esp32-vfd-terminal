#pragma once

#include "weather_state.hpp"

#include <cstdint>
#include <optional>

namespace weather {
// POSIX TZ настраивается один раз вызывающей стороной до запуска других задач.
TimeContext make_time_context(const std::optional<int64_t>& utc_ms, uint64_t monotonic_ms,
                              bool timezone_pair_configured);
}
