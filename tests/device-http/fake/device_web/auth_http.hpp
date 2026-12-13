#pragma once
#include "esp_http_server.h"
#include <cstdint>
namespace device_auth { enum class AuthResult { Ok, Unauthorized, Forbidden }; }
namespace device_web {
class AuthHttp {
public:
    bool same_origin(httpd_req_t*) const { return origin_ok; }
    device_auth::AuthResult authorize(httpd_req_t*, bool mutation, bool, uint64_t) {
        return authorized && (!mutation || csrf_ok) ? device_auth::AuthResult::Ok : device_auth::AuthResult::Unauthorized;
    }
    esp_err_t reject_access(httpd_req_t* request, device_auth::AuthResult) {
        httpd_resp_set_status(request, "401 Unauthorized"); return ESP_OK;
    }
    bool origin_ok = true, authorized = false, csrf_ok = false;
};
}
