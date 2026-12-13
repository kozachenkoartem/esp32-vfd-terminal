#include "weather_screen.hpp"

namespace weather {
bool render_screen(uint8_t* frame, size_t size, const home_fonts_t& fonts,
                   home_data_t clock, const View& view)
{
    clock.independent_weather = true;
    clock.current_known = false;
    clock.icon_known = false;
    clock.low_known = false;
    clock.high_known = false;
    clock.weather = nullptr;
    if (view.current == Freshness::Fresh && view.snapshot.current) {
        const auto& current = *view.snapshot.current;
        if (current.temperature) {
            clock.current = *current.temperature;
            clock.current_known = true;
        }
        if (current.icon) {
            clock.weather = current.icon->c_str();
            clock.icon_known = true;
        }
    }
    if (view.today == Freshness::Fresh && view.snapshot.today) {
        const auto& today = *view.snapshot.today;
        if (today.minimum) {
            clock.low = *today.minimum;
            clock.low_known = true;
        }
        if (today.maximum) {
            clock.high = *today.maximum;
            clock.high_known = true;
        }
    }
    return home_screen_render(frame, size, &fonts, &clock);
}
}
