#include "device_http.hpp"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <map>
#include <vector>

static std::map<httpd_method_t, httpd_uri_t> routes;
static bool fail_post_registration;

size_t httpd_req_get_hdr_value_len(httpd_req_t* req, const char* key) { return req->headers[key].size(); }
esp_err_t httpd_req_get_hdr_value_str(httpd_req_t* req, const char* key, char* out, size_t size)
{
    const auto& value = req->headers[key];
    if (size <= value.size()) return ESP_FAIL;
    std::memcpy(out, value.c_str(), value.size() + 1);
    return ESP_OK;
}
int httpd_req_recv(httpd_req_t* req, char* out, size_t size)
{
    size = std::min(size, req->body.size() - req->position);
    if (!size) return 0;
    std::memcpy(out, req->body.data() + req->position, size);
    req->position += size;
    return static_cast<int>(size);
}
esp_err_t httpd_resp_set_hdr(httpd_req_t*, const char*, const char*) { return ESP_OK; }
esp_err_t httpd_resp_set_status(httpd_req_t* req, const char* status) { req->status = status; return ESP_OK; }
esp_err_t httpd_resp_set_type(httpd_req_t*, const char*) { return ESP_OK; }
esp_err_t httpd_resp_send(httpd_req_t* req, const char* body, long size) { req->response.assign(body, size); return ESP_OK; }
esp_err_t httpd_register_uri_handler(httpd_handle_t, const httpd_uri_t* route)
{
    if (route->method == HTTP_POST && fail_post_registration) return ESP_FAIL;
    routes[route->method] = *route; return ESP_OK;
}
esp_err_t httpd_unregister_uri_handler(httpd_handle_t, const char*, httpd_method_t method) { routes.erase(method); return ESP_OK; }

class FakeStore final : public device_storage::KeyValueStore {
public:
    device_storage::Result get(const std::string&, std::vector<uint8_t>* out) const override {
        if (!present) return device_storage::Result::NotFound;
        *out = bytes; return device_storage::Result::Ok;
    }
    device_storage::Result put(const std::string&, const std::vector<uint8_t>& input) override {
        ++writes; bytes = input; present = true; return device_storage::Result::Ok;
    }
    device_storage::Result erase(const std::string&) override { assert(false); return device_storage::Result::Failed; }
    bool present = false; int writes = 0; std::vector<uint8_t> bytes;
};

static httpd_req_t invoke(httpd_method_t method, const std::string& body = {})
{
    httpd_req_t request; request.method = method; request.user_ctx = routes.at(method).user_ctx;
    request.body = body; request.content_len = static_cast<int>(body.size());
    request.headers["Content-Type"] = "application/json";
    (void)routes.at(method).handler(&request);
    return request;
}

int main()
{
    FakeStore flash;
    weather::DeviceSettings settings(flash);
    assert(settings.initialize() == weather::ConfigResult::Default);
    device_web::AuthHttp auth;
    vfd_device::Http http(settings);
    fail_post_registration = true;
    assert(!http.register_routes(nullptr, auth) && routes.empty());
    fail_post_registration = false;
    assert(http.register_routes(nullptr, auth));
    assert(invoke(HTTP_GET).status == "401 Unauthorized");
    const std::string body = R"({"enabled":"true","topic":"demo/weather/state","location_id":"demo-site","publisher_id":"demo-server","iana_timezone":"Etc/UTC","posix_timezone":"UTC0"})";
    assert(invoke(HTTP_POST, body).status == "401 Unauthorized" && flash.writes == 0);
    auth.authorized = true;
    assert(invoke(HTTP_GET).status == "200 OK");
    assert(invoke(HTTP_POST, body).status == "401 Unauthorized" && flash.writes == 0);
    auth.csrf_ok = true; auth.origin_ok = false;
    assert(invoke(HTTP_POST, body).status == "403 Forbidden" && flash.writes == 0);
    auth.origin_ok = true;
    assert(invoke(HTTP_POST, body).status == "200 OK" && flash.writes == 1);
    auto status = invoke(HTTP_GET);
    assert(status.status == "200 OK" && status.response.find("\"pending_restart\":true") != std::string::npos);
    assert(status.response.find("\"receiver_available\":false") != std::string::npos);
    assert(invoke(HTTP_POST, "{}").status == "400 Bad Request" && flash.writes == 1);
    assert(invoke(HTTP_POST, std::string(1025, 'x')).status == "413 Payload Too Large" && flash.writes == 1);
    return 0;
}
