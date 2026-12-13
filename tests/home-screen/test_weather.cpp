#include "home_screen_fonts.h"
#include "weather_screen.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>

using namespace weather;

static bool pixel_at(const uint8_t* frame, unsigned x, unsigned y)
{
    const unsigned bit = y * HOME_WIDTH + x;
    return (frame[bit / 8] & (0x80u >> (bit % 8))) != 0;
}

int main()
{
    Snapshot snapshot;
    snapshot.location_id = "demo-site";
    snapshot.publisher_id = "demo-server";
    snapshot.source = "open-meteo";
    snapshot.revision = 1;
    snapshot.received_at = 1796892300;
    snapshot.timezone = "Etc/UTC";
    snapshot.current = Current{5, "sun", 1796892000, 1796893800};
    snapshot.today = Today{"2026-12-10", -2, 8, 1796895000};
    State state("demo-site", "demo-server", "Etc/UTC");
    assert(state.accept(snapshot) == Accept::Applied);
    home_data_t clock{};
    clock.hour = 8; clock.minute = 45; clock.day = 10; clock.month = 12;
    clock.weekday = 3; clock.time_known = true;
    const auto fonts = home_screen_fonts();
    uint8_t frame[HOME_FRAME_BYTES], expected[HOME_FRAME_BYTES];
    FILE* file = std::fopen(VECTOR_DIR "/normal.bin", "rb");
    assert(file && std::fread(expected, 1, sizeof(expected), file) == sizeof(expected));
    assert(std::fclose(file) == 0);
    const TimeContext now{true, 1796892300, 0, true, "2026-12-10", 1796947200};
    assert(render_screen(frame, sizeof(frame), fonts, clock, state.view(now)));
    assert(std::memcmp(frame, expected, sizeof(frame)) == 0);

    auto expired = state.view({true, 1796893800, 1500000, true, "2026-12-10", 1796947200});
    assert(expired.current == Freshness::Expired && expired.today == Freshness::Fresh);
    assert(render_screen(frame, sizeof(frame), fonts, clock, expired));
    assert(pixel_at(frame, 100, 27));
    for (unsigned x = 90; x < 115; ++x) assert(!pixel_at(frame, x, 26));

    snapshot.revision = 2;
    snapshot.received_at = 1796893800;
    snapshot.current->valid_at = 1796893800;
    snapshot.current->expires_at = 1796896500;
    snapshot.today->expires_at = 1796896500;
    snapshot.current->temperature.reset();
    snapshot.today->maximum.reset();
    assert(state.accept(snapshot) == Accept::Applied);
    const auto partial = state.view({true, 1796893800, 1500000, true, "2026-12-10", 1796947200});
    assert(partial.current == Freshness::Fresh && partial.today == Freshness::Fresh);
    assert(render_screen(frame, sizeof(frame), fonts, clock, partial));
    for (unsigned x = 90; x < 115; ++x) assert(!pixel_at(frame, x, 27));
    return 0;
}
