#include "weather_state.hpp"

#include <cassert>
#include <cstring>

using namespace weather;

static Snapshot sample()
{
    Snapshot s;
    s.location_id = "demo-site";
    s.publisher_id = "demo-server";
    s.source = "open-meteo";
    s.revision = 42;
    s.received_at = 1894708800;
    s.timezone = "Etc/UTC";
    s.current = Current{4, "cloud", 1894708500, 1894711200};
    s.today = Today{"2030-01-15", -2, 7, 1894711500};
    return s;
}

static TimeContext clock_at(int64_t now, uint64_t mono)
{
    return {true, now, mono, true, "2030-01-15", 1894752000};
}

int main()
{
    State state("demo-site", "demo-server", "Etc/UTC");
    Snapshot base = sample();
    assert(state.accept(base) == Accept::Applied);
    assert(state.view({}).current == Freshness::UnknownTime);
    auto view = state.view(clock_at(1894708860, 1000));
    assert(view.current == Freshness::Fresh && view.today == Freshness::Fresh);
    assert(state.accept(base) == Accept::Duplicate);
    auto invalid_deadline = base;
    invalid_deadline.revision = 43;
    invalid_deadline.today->expires_at = 1894752001;
    const auto verified_clock = clock_at(1894708860, 1000);
    assert(state.accept(invalid_deadline, &verified_clock) == Accept::Invalid);
    assert(state.accept(base) == Accept::Duplicate);
    Snapshot altered = base;
    altered.current->temperature = 5;
    assert(state.accept(altered) == Accept::Conflict);
    altered = base;
    altered.revision = 41;
    assert(state.accept(altered) == Accept::Older);
    altered = base;
    altered.location_id = "other-site";
    altered.revision = 43;
    assert(state.accept(altered) == Accept::WrongBinding);
    altered = base;
    altered.revision = 43;
    altered.current->temperature = 100;
    assert(state.accept(altered) == Accept::Invalid);
    assert(state.accept(base) == Accept::Duplicate);

    view = state.view(clock_at(1894711199, 2340000));
    assert(view.current == Freshness::Fresh && view.today == Freshness::Fresh);
    view = state.view(clock_at(1894711200, 2341000));
    assert(view.current == Freshness::Expired && view.today == Freshness::Fresh);
    view = state.view(clock_at(1894709000, 2342000));
    assert(view.current == Freshness::Expired);
    view = state.view(clock_at(1894711500, 2641000));
    assert(view.today == Freshness::Expired);

    Snapshot empty = base;
    empty.revision = 43;
    empty.received_at.reset();
    empty.timezone.reset();
    empty.current.reset();
    empty.today.reset();
    assert(state.accept(empty) == Accept::Applied);
    view = state.view(clock_at(1894711501, 2642000));
    assert(view.current == Freshness::Missing && view.today == Freshness::Missing);

    State reboot("demo-site", "demo-server", "Etc/UTC");
    assert(reboot.accept(base) == Accept::Applied);
    assert(reboot.view(clock_at(1894708860, 0)).current == Freshness::Fresh);
    auto wrong_zone = clock_at(1894708860, 1);
    wrong_zone.timezone_verified = false;
    view = reboot.view(wrong_zone);
    assert(view.current == Freshness::Fresh && view.today == Freshness::UnknownZone);
    wrong_zone.timezone_verified = true;
    wrong_zone.local_date = "2030-01-16";
    wrong_zone.next_local_midnight = 1894838400;
    assert(reboot.view(wrong_zone).today == Freshness::WrongDate);

    Snapshot partial = base;
    partial.revision = 43;
    partial.current->temperature.reset();
    partial.today->maximum.reset();
    assert(reboot.accept(partial) == Accept::Applied);
    view = reboot.view(clock_at(1894708861, 1000));
    assert(view.current == Freshness::Fresh && !view.snapshot.current->temperature);
    assert(view.today == Freshness::Fresh && !view.snapshot.today->maximum);
    partial.revision = 44;
    partial.current->icon.reset();
    assert(reboot.accept(partial) == Accept::Invalid);

    State future("demo-site", "demo-server", "Etc/UTC");
    Snapshot skew = base;
    skew.received_at = 1894709100;
    skew.current->valid_at = 1894709100;
    skew.current->expires_at = 1894711800;
    assert(future.accept(skew) == Accept::Applied);
    assert(future.view(clock_at(1894708800, 0)).current == Freshness::Fresh);
    State excessive("demo-site", "demo-server", "Etc/UTC");
    ++*skew.received_at;
    ++skew.current->valid_at;
    ++skew.current->expires_at;
    assert(excessive.accept(skew) == Accept::Applied);
    assert(excessive.view(clock_at(1894708800, 0)).current == Freshness::UnknownTime);
    Snapshot received_future = base;
    received_future.received_at = 1894709101;
    State future_receipt("demo-site", "demo-server", "Etc/UTC");
    assert(future_receipt.accept(received_future) == Accept::Applied);
    auto unknown = future_receipt.view(clock_at(1894708800, 0));
    assert(unknown.current == Freshness::UnknownTime && unknown.today == Freshness::UnknownTime);
    assert(future_receipt.view(clock_at(1894708801, 1000)).current == Freshness::Fresh);

    State rollback("demo-site", "demo-server", "Etc/UTC");
    assert(rollback.accept(base) == Accept::Applied);
    assert(rollback.view(clock_at(1894711199, 0)).current == Freshness::Fresh);
    assert(rollback.view(clock_at(1894700000, 1000)).current == Freshness::Expired);
    assert(rollback.view(clock_at(1894700000, 2000)).current == Freshness::Expired);
    assert(rollback.view({}).current == Freshness::Expired);

    State fractional("demo-site", "demo-server", "Etc/UTC");
    assert(fractional.accept(base) == Accept::Applied);
    assert(fractional.view(clock_at(1894711199, 0)).current == Freshness::Fresh);
    for (uint64_t ms = 100; ms < 1000; ms += 100)
        assert(fractional.view(clock_at(1894700000, ms)).current == Freshness::Fresh);
    assert(fractional.view(clock_at(1894700000, 1000)).current == Freshness::Expired);

    State separate("demo-site", "demo-server", "Etc/UTC");
    Snapshot short_today = base;
    short_today.today->expires_at = 1894708870;
    assert(separate.accept(short_today) == Accept::Applied);
    view = separate.view(clock_at(1894708860, 0));
    assert(view.current == Freshness::Fresh && view.today == Freshness::Fresh);
    view = separate.view(clock_at(1894708870, 10000));
    assert(view.current == Freshness::Fresh && view.today == Freshness::Expired);

    State zone_mismatch("demo-site", "demo-server", "Etc/UTC");
    Snapshot other_zone = base;
    other_zone.timezone = "Europe/Berlin";
    assert(zone_mismatch.accept(other_zone) == Accept::Applied);
    view = zone_mismatch.view(clock_at(1894708860, 0));
    assert(view.current == Freshness::Fresh && view.today == Freshness::UnknownZone);

    State time_fault("demo-site", "demo-server", "Etc/UTC");
    assert(time_fault.accept(base) == Accept::Applied);
    assert(time_fault.view(clock_at(1894708860, 1000)).current == Freshness::Fresh);
    assert(time_fault.view(clock_at(1894708861, 999)).current == Freshness::UnknownTime);
    assert(time_fault.view(clock_at(1894708862, 2000)).current == Freshness::UnknownTime);

    const char topic[] = "demo/weather/state";
    const uint8_t bytes[] = {'a', 'b', 'c', 'd', 'e'};
    Assembler assembler(topic);
    assert(assembler.push({topic, sizeof(topic)-1, bytes, 2, 0, 5}) == FragmentResult::Pending);
    assert(assembler.push({nullptr, 0, bytes+2, 3, 2, 5}) == FragmentResult::Complete);
    assert(assembler.size() == sizeof(bytes) && std::memcmp(assembler.payload(), bytes, sizeof(bytes)) == 0);
    assert(assembler.push({topic, sizeof(topic)-1, nullptr, 0, 0, 5}) == FragmentResult::Pending);
    assert(assembler.push({nullptr, 0, bytes, 5, 0, 5}) == FragmentResult::Complete);
    assert(assembler.push({topic, sizeof(topic)-1, bytes, 2, 0, 5}) == FragmentResult::Pending);
    assembler.reset();
    assert(assembler.push({nullptr, 0, bytes+2, 3, 2, 5}) == FragmentResult::Rejected);
    assert(assembler.push({topic, sizeof(topic)-1, bytes, 2, 0, 5}) == FragmentResult::Pending);
    assert(assembler.push({nullptr, 0, bytes+2, 2, 3, 5}) == FragmentResult::Rejected);
    assert(assembler.size() == 0);
    assert(assembler.push({topic, sizeof(topic)-1, bytes, 2, 0, 5}) == FragmentResult::Pending);
    assert(assembler.push({"bad", 3, bytes+2, 3, 2, 5}) == FragmentResult::Rejected);
    assert(assembler.push({topic, sizeof(topic)-1, bytes, 2, 0, 5, 5}) == FragmentResult::Pending);
    assert(assembler.push({nullptr, 0, bytes+2, 3, 2, 5, 6}) == FragmentResult::Rejected);
    assert(assembler.push({topic, sizeof(topic)-1, bytes, 5, 0, 4}) == FragmentResult::Rejected);
    assert(assembler.push({topic, sizeof(topic)-1, bytes, 1, 0, 1025}) == FragmentResult::Rejected);
    assert(assembler.push({topic, sizeof(topic)-1, nullptr, 0, 0, 0}) == FragmentResult::Rejected);
    Assembler wildcard("demo/+/state");
    assert(wildcard.push({topic, sizeof(topic)-1, bytes, 5, 0, 5}) == FragmentResult::Rejected);
    return 0;
}
