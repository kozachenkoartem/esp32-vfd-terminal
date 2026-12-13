#include "device_http.hpp"

#include "device_web/json.hpp"
#include "esp_timer.h"
#include "sdkconfig.h"

#include <map>
#include <string>

namespace vfd_device {
namespace {
constexpr size_t kMaxBody = 1024;
constexpr size_t kMaxType = 128;
constexpr char kPath[] = "/api/device/weather";
#if CONFIG_VFD_EXPERIMENTAL_SUBSCRIBER
constexpr bool kReceiverAvailable = true;
#else
constexpr bool kReceiverAvailable = false;
#endif

esp_err_t response(httpd_req_t* request, const char* status, const std::string& body)
{
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_status(request, status);
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_send(request, body.data(), body.size());
}

constexpr char kScript[] = R"JS(
globalThis.deviceExtension=(root,call,show)=>{
  root.innerHTML='<h2>Weather receiver</h2><p id="weatherInfo"></p><form id="weatherForm"><label><input id="weatherEnabled" type="checkbox"> Enable receiver</label><label>Weather topic <input id="weatherTopic" maxlength="128"></label><label>Location ID <input id="weatherLocation" maxlength="32"></label><label>Publisher ID <input id="weatherPublisher" maxlength="32"></label><label>IANA timezone <input id="weatherIana" maxlength="64"></label><label>Matching POSIX TZ <input id="weatherPosix" maxlength="128"></label><button>Save</button></form><button id="weatherRefresh" type="button">Refresh</button>';
  const el=id=>root.querySelector('#'+id);let alive=true;
  const refresh=async()=>{const s=await call('/api/device/weather');if(!alive)return;el('weatherEnabled').checked=s.enabled;el('weatherTopic').value=s.topic;el('weatherLocation').value=s.location_id;el('weatherPublisher').value=s.publisher_id;el('weatherIana').value=s.iana_timezone;el('weatherPosix').value=s.posix_timezone;el('weatherInfo').textContent=(s.receiver_available?'Experimental receiver available':'Receiver disabled in this build')+(s.pending_restart?'; saved changes require a full power cycle':'')+'. Timezone rules must match the configured IANA zone.';};
  el('weatherRefresh').onclick=()=>refresh().catch(e=>show(e.message));
  el('weatherForm').onsubmit=async e=>{e.preventDefault();const button=e.target.querySelector('button');button.disabled=true;try{const s={enabled:el('weatherEnabled').checked?'true':'false',topic:el('weatherTopic').value,location_id:el('weatherLocation').value,publisher_id:el('weatherPublisher').value,iana_timezone:el('weatherIana').value,posix_timezone:el('weatherPosix').value};await call('/api/device/weather','POST',s);show('Saved. Fully power-cycle the display and terminal to apply.');await refresh();}catch(error){show(error.message);}finally{button.disabled=false;}};
  refresh().catch(e=>show(e.message));return()=>{alive=false;};
};
)JS";
}

std::string_view Http::script() { return kScript; }

bool Http::register_routes(httpd_handle_t server, device_web::AuthHttp& auth)
{
    auth_ = &auth;
    const httpd_uri_t get = {.uri = kPath, .method = HTTP_GET, .handler = dispatch, .user_ctx = this};
    const httpd_uri_t post = {.uri = kPath, .method = HTTP_POST, .handler = dispatch, .user_ctx = this};
    if (httpd_register_uri_handler(server, &get) != ESP_OK) return false;
    if (httpd_register_uri_handler(server, &post) == ESP_OK) return true;
    (void)httpd_unregister_uri_handler(server, kPath, HTTP_GET);
    return false;
}

esp_err_t Http::dispatch(httpd_req_t* request)
{ return static_cast<Http*>(request->user_ctx)->handle(request); }

esp_err_t Http::handle(httpd_req_t* request)
{
    const bool mutation = request->method == HTTP_POST;
    if (mutation && !auth_->same_origin(request)) return response(request, "403 Forbidden", "{\"error\":\"Cross-origin request denied\"}");
    const auto access = auth_->authorize(request, mutation, false, static_cast<uint64_t>(esp_timer_get_time() / 1000));
    if (access != device_auth::AuthResult::Ok) return auth_->reject_access(request, access);
    if (!mutation) {
        const auto status = settings_.status();
        if (!status.ready || status.storage_error) return response(request, "503 Service Unavailable", "{\"error\":\"Device settings unavailable\"}");
        const auto& c = status.saved;
        return response(request, "200 OK", std::string("{\"enabled\":") + (c.enabled ? "true" : "false") +
            ",\"topic\":" + device_web::json_quote(c.topic) + ",\"location_id\":" + device_web::json_quote(c.location_id) +
            ",\"publisher_id\":" + device_web::json_quote(c.publisher_id) + ",\"iana_timezone\":" + device_web::json_quote(c.iana_timezone) +
            ",\"posix_timezone\":" + device_web::json_quote(c.posix_timezone) +
            ",\"pending_restart\":" + (status.pending_restart ? "true" : "false") +
            ",\"receiver_available\":" + (kReceiverAvailable ? "true}" : "false}"));
    }
    if (request->content_len <= 0 || static_cast<size_t>(request->content_len) > kMaxBody) {
        httpd_resp_set_hdr(request, "Connection", "close");
        response(request, "413 Payload Too Large", "{\"error\":\"Invalid request size\"}");
        return ESP_FAIL;
    }
    std::string body(request->content_len, '\0');
    for (size_t read = 0; read < body.size();) {
        const int count = httpd_req_recv(request, body.data() + read, body.size() - read);
        if (count <= 0) return ESP_FAIL;
        read += static_cast<size_t>(count);
    }
    const size_t length = httpd_req_get_hdr_value_len(request, "Content-Type");
    if (!length || length > kMaxType) return response(request, "400 Bad Request", "{\"error\":\"Invalid content type\"}");
    std::string type(length + 1, '\0');
    if (httpd_req_get_hdr_value_str(request, "Content-Type", type.data(), type.size()) != ESP_OK) return ESP_FAIL;
    type.resize(length);
    std::map<std::string, std::string> fields;
    if (!device_web::parse_json(type, body, {"enabled", "topic", "location_id", "publisher_id", "iana_timezone", "posix_timezone"}, kMaxBody, &fields) ||
        fields.size() != 6 || (fields["enabled"] != "true" && fields["enabled"] != "false"))
        return response(request, "400 Bad Request", "{\"error\":\"Invalid settings\"}");
    weather::Config value{fields["enabled"] == "true", fields["topic"], fields["location_id"],
                          fields["publisher_id"], fields["iana_timezone"], fields["posix_timezone"]};
    const auto result = settings_.save(value);
    if (result == weather::ConfigResult::Invalid) return response(request, "400 Bad Request", "{\"error\":\"Invalid settings\"}");
    if (result != weather::ConfigResult::Ok) return response(request, "503 Service Unavailable", "{\"error\":\"Storage unavailable\"}");
    return response(request, "200 OK", "{\"saved\":true}");
}
}
