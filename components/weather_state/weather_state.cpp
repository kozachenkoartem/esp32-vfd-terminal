#include "weather_state.hpp"

#include <algorithm>
#include <utility>

namespace weather {
namespace {
constexpr int64_t kMaxTime = 4102444799LL;
constexpr int64_t kFutureTolerance = 300;
constexpr int64_t kCurrentMaxAge = 45 * 60;
constexpr uint64_t kMsPerSecond = 1000;

bool identifier(const std::string& value)
{
    if (value.empty() || value.size() > 32) return false;
    for (size_t i = 0; i < value.size(); ++i) {
        const char c = value[i];
        const bool base = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (!base && (i == 0 || (c != '_' && c != '-'))) return false;
    }
    return true;
}

bool valid_date(const std::string& date)
{
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') return false;
    for (size_t i = 0; i < date.size(); ++i)
        if (i != 4 && i != 7 && (date[i] < '0' || date[i] > '9')) return false;
    const int year = (date[0]-'0')*1000 + (date[1]-'0')*100 + (date[2]-'0')*10 + date[3]-'0';
    const int month = (date[5]-'0')*10 + date[6]-'0';
    const int day = (date[8]-'0')*10 + date[9]-'0';
    if (year < 1970 || year > 2100 || month < 1 || month > 12) return false;
    static constexpr int lengths[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return day >= 1 && day <= lengths[month - 1] + (month == 2 && leap ? 1 : 0);
}

bool value_ok(const std::optional<int>& value)
{ return !value || (*value >= -99 && *value <= 99); }
bool time_ok(int64_t value) { return value >= 0 && value <= kMaxTime; }
bool icon_ok(const std::string& icon)
{
    return icon == "sun" || icon == "partly_cloudy" || icon == "cloud" ||
           icon == "rain" || icon == "snow" || icon == "fog" || icon == "storm";
}

bool valid(const Snapshot& value)
{
    if (!identifier(value.location_id) || !identifier(value.publisher_id) ||
        !identifier(value.source) || value.revision == 0) return false;
    if (value.timezone && (value.timezone->empty() || value.timezone->size() > 64 ||
        std::any_of(value.timezone->begin(), value.timezone->end(), [](unsigned char c) {
            return c < 0x20 || c == 0x7f;
        }))) return false;
    if ((value.current || value.today) && !value.received_at) return false;
    if (value.received_at && !time_ok(*value.received_at)) return false;
    if (value.current) {
        const auto& c = *value.current;
        if ((!c.temperature && !c.icon) || !value_ok(c.temperature) ||
            (c.icon && !icon_ok(*c.icon)) || !time_ok(c.valid_at) || !time_ok(c.expires_at) ||
            c.expires_at <= *value.received_at ||
            c.expires_at > c.valid_at + kCurrentMaxAge) return false;
    }
    if (value.today) {
        const auto& t = *value.today;
        if (!value.timezone || (!t.minimum && !t.maximum) || !value_ok(t.minimum) ||
            !value_ok(t.maximum) || (t.minimum && t.maximum && *t.minimum > *t.maximum) ||
            !valid_date(t.date) || !time_ok(t.expires_at) || t.expires_at <= *value.received_at)
            return false;
    }
    return true;
}

bool equal(const Snapshot& a, const Snapshot& b)
{
    if (a.location_id != b.location_id || a.publisher_id != b.publisher_id ||
        a.source != b.source || a.revision != b.revision || a.received_at != b.received_at ||
        a.timezone != b.timezone || a.current.has_value() != b.current.has_value() ||
        a.today.has_value() != b.today.has_value()) return false;
    if (a.current && (a.current->temperature != b.current->temperature ||
        a.current->icon != b.current->icon || a.current->valid_at != b.current->valid_at ||
        a.current->expires_at != b.current->expires_at)) return false;
    if (a.today && (a.today->date != b.today->date || a.today->minimum != b.today->minimum ||
        a.today->maximum != b.today->maximum || a.today->expires_at != b.today->expires_at)) return false;
    return true;
}
}

State::State(std::string location_id, std::string publisher_id, std::string timezone)
    : location_id_(std::move(location_id)), publisher_id_(std::move(publisher_id)),
      timezone_(std::move(timezone)) {}

bool valid_snapshot(const Snapshot& value) { return valid(value); }
bool valid_identifier(const std::string& value) { return identifier(value); }

Accept State::accept(const Snapshot& value, const TimeContext* clock)
{
    if (!valid(value)) return Accept::Invalid;
    if (value.location_id != location_id_ || value.publisher_id != publisher_id_) return Accept::WrongBinding;
    if (clock && clock->trusted && time_ok(clock->utc_seconds) && clock->timezone_verified && value.today && value.timezone &&
        *value.timezone == timezone_ && valid_date(clock->local_date) &&
        value.today->date == clock->local_date && time_ok(clock->next_local_midnight) &&
        clock->next_local_midnight > clock->utc_seconds &&
        value.today->expires_at > clock->next_local_midnight) return Accept::Invalid;
    if (snapshot_) {
        if (value.revision < snapshot_->revision) return Accept::Older;
        if (value.revision == snapshot_->revision) return equal(value, *snapshot_) ? Accept::Duplicate : Accept::Conflict;
    }
    snapshot_ = value;
    current_expired_ = false;
    today_expired_ = false;
    return Accept::Applied;
}

View State::view(const TimeContext& clock)
{
    View result;
    if (!snapshot_) return result;
    result.snapshot = *snapshot_;
    auto unknown_time = [&] {
        result.current = !snapshot_->current ? Freshness::Missing :
            current_expired_ ? Freshness::Expired : Freshness::UnknownTime;
        result.today = !snapshot_->today ? Freshness::Missing :
            today_expired_ ? Freshness::Expired : Freshness::UnknownTime;
        return result;
    };
    if (!clock.trusted || !time_ok(clock.utc_seconds) || monotonic_fault_) {
        return unknown_time();
    }
    int64_t now = clock.utc_seconds;
    if (have_clock_) {
        if (clock.monotonic_ms < reference_ms_) {
            monotonic_fault_ = true;
            return unknown_time();
        }
        const uint64_t delta = (clock.monotonic_ms - reference_ms_) / kMsPerSecond;
        const int64_t projected = reference_seconds_ > kMaxTime ||
            delta > static_cast<uint64_t>(kMaxTime - reference_seconds_)
            ? kMaxTime + 1 : reference_seconds_ + static_cast<int64_t>(delta);
        now = std::max(now, projected);
    }
    // Сохраняем исходную точку до продвижения хотя бы на секунду, не теряя дробные интервалы.
    if (!have_clock_ || now > reference_seconds_) {
        reference_seconds_ = now;
        reference_ms_ = clock.monotonic_ms;
        have_clock_ = true;
    }
    const bool received_trusted = !snapshot_->received_at || *snapshot_->received_at <= now + kFutureTolerance;
    if (snapshot_->current) {
        const auto& c = *snapshot_->current;
        if (current_expired_) result.current = Freshness::Expired;
        else if (!received_trusted || c.valid_at > now + kFutureTolerance) result.current = Freshness::UnknownTime;
        else if (now >= c.expires_at) { current_expired_ = true; result.current = Freshness::Expired; }
        else result.current = Freshness::Fresh;
    }
    if (snapshot_->today) {
        const auto& t = *snapshot_->today;
        if (today_expired_) result.today = Freshness::Expired;
        else if (!received_trusted) result.today = Freshness::UnknownTime;
        else if (!clock.timezone_verified || !snapshot_->timezone || *snapshot_->timezone != timezone_ ||
                 !valid_date(clock.local_date) || clock.next_local_midnight <= now) result.today = Freshness::UnknownZone;
        else if (now >= t.expires_at) { today_expired_ = true; result.today = Freshness::Expired; }
        else if (t.date != clock.local_date || t.expires_at > clock.next_local_midnight) result.today = Freshness::WrongDate;
        else result.today = Freshness::Fresh;
    }
    return result;
}
}
