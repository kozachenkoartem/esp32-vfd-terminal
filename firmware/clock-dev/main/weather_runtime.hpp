#pragma once

#include "weather_clock.hpp"
#include "weather_config.hpp"
#include "weather_mqtt_esp.hpp"

#include <memory>
#include <mutex>

namespace managed_example { class PortalSettings; }
namespace vfd_device {
class WeatherRuntime {
public:
    bool start(const weather::Config& config, bool timezone_ready);
    bool attach(managed_example::PortalSettings& settings);
    bool copy_view(weather::View* result);
private:
    static void task_entry(void* context);
    void run();
    weather::Config config_;
    weather_mqtt::EspPort port_;
    std::unique_ptr<weather_mqtt::Bridge> bridge_;
    std::unique_ptr<weather_mqtt::EspEventTap> tap_;
    std::mutex mutex_;
    weather::View latest_;
    bool timezone_pair_ = false;
};
}
