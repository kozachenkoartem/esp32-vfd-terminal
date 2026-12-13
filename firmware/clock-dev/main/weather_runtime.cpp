#include "weather_runtime.hpp"

#include "device_time/sntp.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "portal_settings.hpp"
#include "sdkconfig.h"

#include <new>
#include <utility>

namespace vfd_device {
namespace {
constexpr uint32_t kStackBytes = 8192;
constexpr UBaseType_t kPriority = 4;
constexpr unsigned kPollMs = 100;
#if CONFIG_VFD_DIAGNOSTIC_WEATHER
constexpr unsigned kDiagnosticInterval = 50;
#endif
}

bool WeatherRuntime::start(const weather::Config& config, bool timezone_ready)
{
#if CONFIG_VFD_EXPERIMENTAL_SUBSCRIBER
    if (!config.enabled) return true;
    if (!weather::valid_config(config) || bridge_) return false;
    config_ = config;
#if CONFIG_VFD_EXPERIMENTAL_TRUST_TZ_PAIR
    timezone_pair_ = timezone_ready && !config.iana_timezone.empty() &&
                     !config.posix_timezone.empty() && config.posix_timezone == CONFIG_VFD_TIMEZONE;
#else
    (void)timezone_ready;
#endif
    bridge_.reset(new (std::nothrow) weather_mqtt::Bridge(config_, port_));
    if (!bridge_) return false;
    tap_.reset(new (std::nothrow) weather_mqtt::EspEventTap(*bridge_));
    if (!tap_) { bridge_.reset(); return false; }
    if (xTaskCreate(task_entry, "vfd_weather", kStackBytes, this, kPriority, nullptr) != pdPASS) {
        tap_.reset(); bridge_.reset(); return false;
    }
    return true;
#else
    (void)config;
    (void)timezone_ready;
    return true;
#endif
}

bool WeatherRuntime::attach(managed_example::PortalSettings& settings)
{
    return !tap_ || settings.set_mqtt_event_tap(tap_.get());
}

bool WeatherRuntime::copy_view(weather::View* result)
{
    if (!result || !mutex_.try_lock()) return false;
    *result = latest_;
    mutex_.unlock();
    return true;
}

void WeatherRuntime::task_entry(void* context)
{ static_cast<WeatherRuntime*>(context)->run(); }

void WeatherRuntime::run()
{
#if CONFIG_VFD_DIAGNOSTIC_WEATHER
    unsigned diagnostic_counter = 0;
#endif
    for (;;) {
        const auto snapshot = device_time::SntpService::instance().snapshot();
#if CONFIG_VFD_EXPERIMENTAL_TRUST_SNTP
        const auto utc = snapshot.timestamp_ms;
#else
        const std::optional<int64_t> utc;
#endif
        const auto clock = weather::make_time_context(utc, snapshot.elapsed_ms, timezone_pair_);
        bridge_->poll(clock, snapshot.elapsed_ms);
        auto value = bridge_->view(clock);
#if CONFIG_VFD_DIAGNOSTIC_WEATHER
        if (++diagnostic_counter >= kDiagnosticInterval) {
            diagnostic_counter = 0;
            ESP_LOGI("vfd_weather", "snapshot=%u current_fresh=%u today_fresh=%u stack_free=%u",
                     static_cast<unsigned>(value.snapshot.revision != 0),
                     static_cast<unsigned>(value.current == weather::Freshness::Fresh),
                     static_cast<unsigned>(value.today == weather::Freshness::Fresh),
                     static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
        }
#endif
        {
            std::lock_guard<std::mutex> guard(mutex_);
            latest_ = std::move(value);
        }
        vTaskDelay(pdMS_TO_TICKS(kPollMs));
    }
}
}
