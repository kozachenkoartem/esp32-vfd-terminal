#pragma once

#include "device_web/auth_http.hpp"
#include "weather_device_settings.hpp"

#include <string_view>

namespace vfd_device {
class Http {
public:
    explicit Http(weather::DeviceSettings& settings) : settings_(settings) {}
    bool register_routes(httpd_handle_t server, device_web::AuthHttp& auth);
    static std::string_view script();
private:
    static esp_err_t dispatch(httpd_req_t* request);
    esp_err_t handle(httpd_req_t* request);
    weather::DeviceSettings& settings_;
    device_web::AuthHttp* auth_ = nullptr;
};
}
