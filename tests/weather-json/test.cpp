#include "weather_state.hpp"
#include "weather_session.hpp"

#include <cassert>
#include <string>
#include <vector>

using namespace weather;

static bool parse(const std::string& value, Snapshot* result)
{
    return parse_snapshot(reinterpret_cast<const uint8_t*>(value.data()), value.size(), result);
}

static std::string replace_once(std::string value, const std::string& old, const std::string& replacement)
{
    const auto at = value.find(old);
    assert(at != std::string::npos);
    value.replace(at, old.size(), replacement);
    return value;
}

int main()
{
    const std::string base = R"({"version":1,"location_id":"demo-site","publisher_id":"demo-server","revision":"42","received_at":1894708800,"timezone":"Etc/UTC","current":{"temperature_c":4,"valid_at":1894708500,"expires_at":1894711200,"icon":"cloud"},"today":{"date":"2030-01-15","min_c":-2,"max_c":7,"expires_at":1894711500},"source":"open-meteo"})";
    Snapshot value;
    assert(parse(base, &value));
    assert(value.revision == 42 && value.current && value.current->temperature == 4);
    assert(value.today && value.today->minimum == -2 && value.today->maximum == 7);

    const std::string topic = "demo/weather/state";
    Assembler assembler(topic);
    State state("demo-site", "demo-server", "Etc/UTC");
    const auto* payload = reinterpret_cast<const uint8_t*>(base.data());
    const size_t split = base.size() / 2;
    assert(assembler.push({topic.data(), topic.size(), payload, split, 0, base.size()}) == FragmentResult::Pending);
    assert(state.view({}).current == Freshness::Missing);
    assert(assembler.push({nullptr, 0, payload + split, base.size() - split, split, base.size()}) == FragmentResult::Complete);
    assert(parse_snapshot(assembler.payload(), assembler.size(), &value));
    assert(state.accept(value) == Accept::Applied);
    assert(state.view({}).current == Freshness::UnknownTime);
    const TimeContext now{true, 1894708860, 0, true, "2030-01-15", 1894752000};
    assert(state.view(now).current == Freshness::Fresh);
    assert(state.view(now).today == Freshness::Fresh);

    State destination("demo-site", "demo-server", "Etc/UTC");
    Session session(destination, topic, "demo-site", "demo-server", "Etc/UTC");
    const Fragment whole{topic.data(), topic.size(), payload, base.size(), 0, base.size()};
    assert(session.connected(1));
    assert(session.fragment(1, whole) == SessionResult::Ignored);
    assert(session.subscription_sent(1, 7));
    assert(session.fragment(1, whole) == SessionResult::Pending);
    assert(destination.view({}).current == Freshness::Missing);
    assert(session.subscription_ack(1, 8, 1) == SessionResult::Ignored);
    assert(session.subscription_ack(1, 7, 1) == SessionResult::Applied);
    assert(destination.view(now).current == Freshness::Fresh);
    assert(session.fragment(1, whole) == SessionResult::Duplicate);
    session.disconnected(1);
    assert(destination.view(now).current == Freshness::Fresh);
    assert(session.connected(2));
    assert(session.fragment(1, whole) == SessionResult::Ignored);
    assert(session.subscription_sent(2, 9));
    assert(session.fragment(2, whole) == SessionResult::Pending);
    assert(session.subscription_ack(2, 9, 0) == SessionResult::Rejected);
    assert(session.fragment(2, whole) == SessionResult::Ignored);
    assert(session.subscription_sent(2, 10));
    assert(session.subscription_ack(2, 10, 1) == SessionResult::Pending);
    assert(session.fragment(2, whole) == SessionResult::Duplicate);
    assert(session.fragment(2, {topic.data(), topic.size(), payload, split, 0, base.size()}) == SessionResult::Pending);
    session.disconnected(2);
    assert(session.connected(3));
    assert(session.subscription_sent(3, 11));
    assert(session.fragment(3, {nullptr, 0, payload + split, base.size() - split, split, base.size()}) == SessionResult::Rejected);
    assert(session.subscription_ack(3, 11, 1) == SessionResult::Pending);
    session.set_time_context(now);
    const std::string invalid_deadline = replace_once(
        replace_once(base, "\"revision\":\"42\"", "\"revision\":\"43\""),
        "\"expires_at\":1894711500", "\"expires_at\":1894752001");
    assert(session.fragment(3, {topic.data(), topic.size(), reinterpret_cast<const uint8_t*>(invalid_deadline.data()),
                                invalid_deadline.size(), 0, invalid_deadline.size()}) == SessionResult::Invalid);
    assert(destination.view(now).snapshot.revision == 42);

    const std::string empty = R"({"version":1,"location_id":"demo-site","publisher_id":"demo-server","revision":"1","received_at":null,"timezone":null,"current":null,"today":null,"source":"open-meteo"})";
    assert(parse(empty, &value));
    assert(!value.current && !value.today && !value.received_at);
    assert(parse(replace_once(base, "\"temperature_c\":4", "\"temperature_c\":null"), &value));
    assert(value.current && !value.current->temperature && value.current->icon == "cloud");
    assert(parse(replace_once(base, "\"revision\":\"42\"", "\"revision\":\"18446744073709551615\""), &value));
    assert(value.revision == UINT64_MAX);

    const std::vector<std::string> invalid = {
        replace_once(base, "\"version\":1", "\"version\":true"),
        replace_once(base, "\"version\":1", "\"version\":1.0"),
        replace_once(base, "\"version\":1", "\"version\":1e0"),
        replace_once(base, "\"version\":1", "\"version\":01"),
        replace_once(base, "\"revision\":\"42\"", "\"revision\":\"01\""),
        replace_once(base, "\"revision\":\"42\"", "\"revision\":\"18446744073709551616\""),
        replace_once(base, "\"temperature_c\":4", "\"temperature_c\":true"),
        replace_once(base, "\"temperature_c\":4", "\"temperature_c\":100"),
        replace_once(base, "\"temperature_c\":4", "\"temperature_c\":-0"),
        replace_once(base, "\"icon\":\"cloud\"", "\"icon\":\"unknown\""),
        replace_once(base, "\"icon\":\"cloud\"", "\"icon\":\"cloud\",\"icon\":\"rain\""),
        replace_once(base, "\"source\":\"open-meteo\"", "\"source\":\"open-meteo\",\"extra\":1"),
        replace_once(base, "\"source\":\"open-meteo\"", "\"source\":\"open-meteo\\u0000evil\""),
        replace_once(base, "demo-site", "demo-\nsite"),
        replace_once(base, "Etc/UTC", "Etc/\\nUTC"),
        replace_once(base, "Etc/UTC", "Etc/\\uD800"),
        replace_once(base, "\"today\":{", "\"today\":[{"),
        replace_once(base, "\"date\":\"2030-01-15\"", "\"date\":\"2030-02-29\""),
        replace_once(base, "\"min_c\":-2", "\"min_c\":8"),
        replace_once(base, "\"received_at\":1894708800", "\"received_at\":null"),
        base + "garbage",
        std::string(1025, ' '),
        base.substr(0, base.size() - 1),
    };
    for (const auto& candidate : invalid) {
        Snapshot unchanged;
        unchanged.location_id = "sentinel";
        unchanged.revision = 77;
        assert(!parse(candidate, &unchanged));
        assert(unchanged.location_id == "sentinel" && unchanged.revision == 77);
    }
    std::string invalid_utf8 = base;
    invalid_utf8[invalid_utf8.find("demo-site")] = static_cast<char>(0xff);
    assert(!parse(invalid_utf8, &value));

    uint32_t seed = 0x13579bdu;
    for (unsigned attempt = 0; attempt < 2000; ++attempt) {
        std::string mutation = base;
        seed = seed * 1664525u + 1013904223u;
        const size_t position = seed % mutation.size();
        seed = seed * 1664525u + 1013904223u;
        mutation[position] = static_cast<char>(seed >> 24);
        Snapshot unchanged;
        unchanged.revision = 77;
        if (!parse(mutation, &unchanged)) assert(unchanged.revision == 77);
    }
    return 0;
}
