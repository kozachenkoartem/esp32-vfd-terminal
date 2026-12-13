#include "home_screen_fonts.h"
#include "weather_screen.hpp"
#include "weather_session.hpp"
#include "weather_mqtt_esp.hpp"

#include <cstring>

extern "C" void app_main()
{
    static weather::State state("demo-site", "demo-server", "Etc/UTC");
    static weather::Config config{false, "demo/weather/state", "demo-site", "demo-server", "Etc/UTC", "UTC0"};
    static weather_mqtt::EspPort port;
    static weather_mqtt::Bridge bridge(config, port);
    static weather_mqtt::EspEventTap tap(bridge);
    static weather::Session session(state, "demo/weather/state", "demo-site", "demo-server", "Etc/UTC");
    static uint8_t frame[HOME_FRAME_BYTES];
    const auto fonts = home_screen_fonts();
    home_data_t clock{};
    static constexpr char topic[] = "demo/weather/state";
    static constexpr char payload[] = R"({"version":1,"location_id":"demo-site","publisher_id":"demo-server","revision":"1","received_at":null,"timezone":null,"current":null,"today":null,"source":"open-meteo"})";
    (void)session.connected(1);
    tap.on_mqtt_event(MQTT_EVENT_CONNECTED, nullptr);
    bridge.poll({}, 0);
    (void)session.subscription_sent(1, 1);
    (void)session.fragment(1, {topic, sizeof(topic) - 1,
                               reinterpret_cast<const uint8_t*>(payload), sizeof(payload) - 1,
                               0, sizeof(payload) - 1});
    (void)session.subscription_ack(1, 1, 1);
    (void)weather::render_screen(frame, sizeof(frame), fonts, clock, state.view({}));
}
