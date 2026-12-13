#include "home_screen_fonts.h"
#include "weather_screen.hpp"
#include "weather_session.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

using namespace weather;

int main()
{
    const std::string topic = "demo/weather/state";
    const std::string payload = R"({"version":1,"location_id":"demo-site","publisher_id":"demo-server","revision":"42","received_at":1796892300,"timezone":"Etc/UTC","current":{"temperature_c":5,"valid_at":1796892000,"expires_at":1796893800,"icon":"sun"},"today":{"date":"2026-12-10","min_c":-2,"max_c":8,"expires_at":1796895000},"source":"open-meteo"})";
    State state("demo-site", "demo-server", "Etc/UTC");
    Session session(state, topic, "demo-site", "demo-server", "Etc/UTC");
    assert(session.connected(1));
    assert(session.subscription_sent(1, 7));
    const auto* bytes = reinterpret_cast<const uint8_t*>(payload.data());
    const size_t split = payload.size() / 2;
    assert(session.fragment(1, {topic.data(), topic.size(), bytes, split, 0, payload.size()}) == SessionResult::Pending);
    assert(session.fragment(1, {nullptr, 0, bytes + split, payload.size() - split, split, payload.size()}) == SessionResult::Pending);
    assert(state.view({}).current == Freshness::Missing);
    assert(session.subscription_ack(1, 7, 1) == SessionResult::Applied);
    assert(state.view({}).current == Freshness::UnknownTime);

    const auto fonts = home_screen_fonts();
    home_data_t clock{};
    clock.hour = 8; clock.minute = 45; clock.day = 10; clock.month = 12;
    clock.weekday = 3; clock.time_known = true;
    uint8_t actual[HOME_FRAME_BYTES], expected[HOME_FRAME_BYTES];
    FILE* file = std::fopen(VECTOR_DIR "/normal.bin", "rb");
    assert(file && std::fread(expected, 1, sizeof(expected), file) == sizeof(expected));
    assert(std::fclose(file) == 0);
    const TimeContext now{true, 1796892300, 0, true, "2026-12-10", 1796947200};
    assert(render_screen(actual, sizeof(actual), fonts, clock, state.view(now)));
    assert(std::memcmp(actual, expected, sizeof(actual)) == 0);

    session.disconnected(1);
    const auto offline = state.view({true, 1796892400, 100000, true, "2026-12-10", 1796947200});
    assert(offline.current == Freshness::Fresh && offline.today == Freshness::Fresh);
    const auto expired = state.view({true, 1796893800, 1500000, true, "2026-12-10", 1796947200});
    assert(expired.current == Freshness::Expired && expired.today == Freshness::Fresh);
    assert(render_screen(actual, sizeof(actual), fonts, clock, expired));
    assert(std::memcmp(actual, expected, sizeof(actual)) != 0);

    State after_reboot("demo-site", "demo-server", "Etc/UTC");
    assert(after_reboot.view({}).current == Freshness::Missing);
    Session reconnected(after_reboot, topic, "demo-site", "demo-server", "Etc/UTC");
    assert(reconnected.connected(1) && reconnected.subscription_sent(1, 8));
    assert(reconnected.subscription_ack(1, 8, 1) == SessionResult::Pending);
    assert(reconnected.fragment(1, {topic.data(), topic.size(), bytes, payload.size(), 0, payload.size()}) == SessionResult::Applied);
    assert(after_reboot.view({}).current == Freshness::UnknownTime);
    assert(after_reboot.view(now).current == Freshness::Fresh);
    return 0;
}
