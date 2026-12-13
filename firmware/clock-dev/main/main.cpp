#include "device_time/sntp.hpp"
#include "device_storage/nvs.hpp"
#include "device_http.hpp"
#include "home_screen.h"
#include "home_screen_fonts.h"
#include "noritake_esp32c3.h"
#include "weather_runtime.hpp"
#include "weather_screen.hpp"
#include "mqtt_ca.hpp"
#include "mqtt_client_id.hpp"

#include "esp_log.h"
#include "esp_mac.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#if CONFIG_VFD_EXPERIMENTAL_SUBSCRIBER && !CONFIG_MBEDTLS_HAVE_TIME_DATE
#error "Weather MQTT requires X.509 certificate date verification"
#endif

#include <cstdlib>
#include <cstring>
#include <ctime>

#if defined(VFD_DNS_PROBE)
extern "C" void vfd_dns_probe_start();
#endif

namespace {
constexpr char kTag[] = "vfd_clock";
constexpr uint32_t kStackBytes = 4096;
constexpr unsigned kPollMs = 100;
constexpr int64_t kMillisecondsPerSecond = 1000;
constexpr int64_t kBlinkHalfPeriodMs = 500;
constexpr unsigned kColonX = 31;
constexpr unsigned kColonWidth = 4;
device_storage::NvsStore device_store("vfd_device");
weather::DeviceSettings device_settings(device_store);
vfd_device::Http device_http(device_settings);
vfd_device::WeatherRuntime weather_runtime;
bool timezone_ready = false;

void display_task(void*)
{
    static noritake_vfd_t display;
    if (noritake_esp32c3_init(&display) != ESP_OK) {
        ESP_LOGE(kTag, "Display init failed");
        vTaskDelete(nullptr);
        return;
    }
    const home_fonts_t fonts = home_screen_fonts();
    static uint8_t row_major[HOME_FRAME_BYTES];
    static uint8_t display_frame[NORITAKE_FRAME_BYTES];
    static uint8_t previous_frame[NORITAKE_FRAME_BYTES];
    weather::View weather_view;
    bool have_previous = false;
    for (;;) {
        const auto snapshot = device_time::SntpService::instance().snapshot();
        home_data_t data{};
        if (timezone_ready && snapshot.timestamp_ms.has_value()) {
            const time_t seconds = static_cast<time_t>(*snapshot.timestamp_ms / kMillisecondsPerSecond);
            struct tm local{};
            if (localtime_r(&seconds, &local) != nullptr) {
                data.hour = static_cast<unsigned>(local.tm_hour);
                data.minute = static_cast<unsigned>(local.tm_min);
                data.day = static_cast<unsigned>(local.tm_mday);
                data.month = static_cast<unsigned>(local.tm_mon + 1);
                data.weekday = static_cast<unsigned>((local.tm_wday + 6) % 7);
                data.time_known = true;
                data.hide_colon = (*snapshot.timestamp_ms / kBlinkHalfPeriodMs) % 2 != 0;
            }
        }
        (void)weather_runtime.copy_view(&weather_view);
        if (!weather::render_screen(row_major, sizeof(row_major), fonts, data, weather_view) ||
            !noritake_frame_from_row_major(display_frame, sizeof(display_frame), row_major, sizeof(row_major))) {
            ESP_LOGE(kTag, "Home screen rendering failed");
            break;
        }
        const bool changed = !have_previous || std::memcmp(display_frame, previous_frame, sizeof(display_frame)) != 0;
        if (changed) {
            bool colon_only = have_previous;
            for (unsigned x = 0; colon_only && x < NORITAKE_WIDTH; ++x) {
                if (x >= kColonX && x < kColonX + kColonWidth) continue;
                if (std::memcmp(display_frame + x * NORITAKE_BANDS, previous_frame + x * NORITAKE_BANDS,
                                NORITAKE_BANDS) != 0) colon_only = false;
            }
            const auto sent = colon_only
                ? noritake_show_columns(&display, display_frame, sizeof(display_frame), kColonX, kColonWidth)
                : noritake_show_frame(&display, display_frame, sizeof(display_frame));
            if (sent != NORITAKE_OK) {
                ESP_LOGE(kTag, "Display transfer failed; cycle display power before restart");
                break;
            }
            std::memcpy(previous_frame, display_frame, sizeof(previous_frame));
            have_previous = true;
        }
        vTaskDelay(pdMS_TO_TICKS(kPollMs));
    }
    vTaskDelete(nullptr);
}
}

#if defined(VFD_DNS_PROBE)
#define MANAGED_DEVICE_PREPARE_MQTT_TLS(settings) (settings).require_mqtt_tls("")
#elif CONFIG_VFD_EXPERIMENTAL_SUBSCRIBER
#define MANAGED_DEVICE_PREPARE_MQTT_TLS(settings) do { \
    uint8_t mac[6]{}; \
    (settings).set_mqtt_client_id(esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK ? vfd_device::mqtt_client_id(mac) : std::string{}); \
    (settings).require_mqtt_tls(kMqttCaCertificate); \
} while (0)
#else
#define MANAGED_DEVICE_PREPARE_MQTT_TLS(settings) ((void)0)
#endif
#define MANAGED_DEVICE_PREPARE_MQTT(settings) do { MANAGED_DEVICE_PREPARE_MQTT_TLS(settings); if (!weather_runtime.attach(settings)) ESP_LOGE(kTag, "Weather event tap unavailable"); } while (0)
#define MANAGED_DEVICE_EXTENSION vfd_device::Http::script()
#define MANAGED_DEVICE_EXTRA_ROUTES 2
#define MANAGED_DEVICE_REGISTER_EXTRA(server, auth) device_http.register_routes(server, auth)
#define app_main managed_device_app_main
#include "../../../shared/esp-device-components/examples/managed_device/main/main.cpp"
#undef app_main

extern "C" void app_main()
{
#if defined(VFD_DNS_PROBE)
    vfd_dns_probe_start();
#endif
    if (device_store.initialize() == device_storage::Result::Ok) {
        const auto result = device_settings.initialize();
        if (result != weather::ConfigResult::Ok && result != weather::ConfigResult::Default)
            ESP_LOGE(kTag, "Device settings unavailable");
    } else ESP_LOGE(kTag, "Device settings storage unavailable");
    timezone_ready = CONFIG_VFD_TIMEZONE[0] != '\0' && setenv("TZ", CONFIG_VFD_TIMEZONE, 1) == 0;
    if (timezone_ready) tzset();
    if (!weather_runtime.start(device_settings.status().active, timezone_ready))
        ESP_LOGE(kTag, "Weather task unavailable");
    if (xTaskCreate(display_task, "vfd_display", kStackBytes, nullptr, 4, nullptr) != pdPASS)
        ESP_LOGE(kTag, "Display task creation failed");
    managed_device_app_main();
}
