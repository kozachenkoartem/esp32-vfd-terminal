#pragma once
#include "esp_err.h"
#include <cstddef>
#include <map>
#include <string>
enum httpd_method_t { HTTP_GET, HTTP_POST };
using httpd_handle_t = void*;
struct httpd_req_t {
    void* user_ctx = nullptr;
    httpd_method_t method = HTTP_GET;
    int content_len = 0;
    std::map<std::string, std::string> headers;
    std::string body, status, response;
    size_t position = 0;
};
struct httpd_uri_t { const char* uri; httpd_method_t method; esp_err_t (*handler)(httpd_req_t*); void* user_ctx; };
size_t httpd_req_get_hdr_value_len(httpd_req_t*, const char*);
esp_err_t httpd_req_get_hdr_value_str(httpd_req_t*, const char*, char*, size_t);
int httpd_req_recv(httpd_req_t*, char*, size_t);
esp_err_t httpd_resp_set_hdr(httpd_req_t*, const char*, const char*);
esp_err_t httpd_resp_set_status(httpd_req_t*, const char*);
esp_err_t httpd_resp_set_type(httpd_req_t*, const char*);
esp_err_t httpd_resp_send(httpd_req_t*, const char*, long);
esp_err_t httpd_register_uri_handler(httpd_handle_t, const httpd_uri_t*);
esp_err_t httpd_unregister_uri_handler(httpd_handle_t, const char*, httpd_method_t);
