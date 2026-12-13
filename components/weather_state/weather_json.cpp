#include "weather_state.hpp"

#include "cJSON.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace weather {
namespace {
constexpr size_t kMaxPayload = 1024;
constexpr int64_t kMaxTime = 4102444799LL;

// Ограничиваем вложенность и числовой синтаксис до выделения дерева JSON.
bool lexical_check(const std::string& text)
{
    bool quoted = false;
    unsigned depth = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quoted) {
            if (static_cast<unsigned char>(c) < 0x20) return false;
            if (c == '"') { quoted = false; continue; }
            if (c == '\\') {
                if (++i >= text.size()) return false;
                if (text[i] == 'u' && i + 4 < text.size() &&
                    text.compare(i + 1, 4, "0000") == 0) return false;
            }
            continue;
        }
        if (c == '"') { quoted = true; continue; }
        if (c == '{') { if (++depth > 2) return false; continue; }
        if (c == '}') { if (!depth) return false; --depth; continue; }
        if (c == '[' || c == ']' || c == '+') return false;
        if (c == '-' || (c >= '0' && c <= '9')) {
            const size_t start = i;
            if (text[i] == '-' && (++i >= text.size() || text[i] < '0' || text[i] > '9')) return false;
            const size_t digits = i;
            while (i + 1 < text.size() && text[i + 1] >= '0' && text[i + 1] <= '9') ++i;
            if ((text[digits] == '0' && i != digits) ||
                (text[start] == '-' && text[digits] == '0') ||
                (i + 1 < text.size() && (text[i + 1] == '.' || text[i + 1] == 'e' || text[i + 1] == 'E'))) return false;
        }
    }
    return !quoted && depth == 0;
}

bool object_keys(const cJSON* object, const std::vector<std::string>& expected)
{
    if (!cJSON_IsObject(object)) return false;
    std::vector<std::string> seen;
    for (const cJSON* item = object->child; item; item = item->next) {
        if (!item->string || !valid_utf8(item->string) ||
            std::find(expected.begin(), expected.end(), item->string) == expected.end() ||
            std::find(seen.begin(), seen.end(), item->string) != seen.end()) return false;
        seen.emplace_back(item->string);
    }
    return seen.size() == expected.size();
}

const cJSON* field(const cJSON* object, const char* name)
{ return cJSON_GetObjectItemCaseSensitive(object, name); }

bool string_value(const cJSON* item, std::string* out)
{
    if (!cJSON_IsString(item) || !item->valuestring) return false;
    *out = item->valuestring;
    return valid_utf8(*out);
}

bool optional_string(const cJSON* item, std::optional<std::string>* out)
{
    if (cJSON_IsNull(item)) { out->reset(); return true; }
    std::string value;
    if (!string_value(item, &value)) return false;
    *out = std::move(value);
    return true;
}

bool integer_value(const cJSON* item, int64_t low, int64_t high, int64_t* out)
{
    if (!cJSON_IsNumber(item) || item->valuedouble < static_cast<double>(low) ||
        item->valuedouble > static_cast<double>(high)) return false;
    *out = static_cast<int64_t>(item->valuedouble);
    return static_cast<double>(*out) == item->valuedouble;
}

bool optional_temperature(const cJSON* item, std::optional<int>* out)
{
    if (cJSON_IsNull(item)) { out->reset(); return true; }
    int64_t value;
    if (!integer_value(item, -99, 99, &value)) return false;
    *out = static_cast<int>(value);
    return true;
}

bool revision_value(const cJSON* item, uint64_t* out)
{
    std::string text;
    if (!string_value(item, &text) || text.empty() || text.size() > 20 || text[0] == '0') return false;
    uint64_t value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        const unsigned digit = static_cast<unsigned>(c - '0');
        if (value > (std::numeric_limits<uint64_t>::max() - digit) / 10) return false;
        value = value * 10 + digit;
    }
    *out = value;
    return true;
}

bool parse_current(const cJSON* item, std::optional<Current>* out)
{
    if (cJSON_IsNull(item)) { out->reset(); return true; }
    if (!object_keys(item, {"temperature_c", "valid_at", "expires_at", "icon"})) return false;
    Current value;
    if (!optional_temperature(field(item, "temperature_c"), &value.temperature) ||
        !integer_value(field(item, "valid_at"), 0, kMaxTime, &value.valid_at) ||
        !integer_value(field(item, "expires_at"), 0, kMaxTime, &value.expires_at) ||
        !optional_string(field(item, "icon"), &value.icon)) return false;
    *out = std::move(value);
    return true;
}

bool parse_today(const cJSON* item, std::optional<Today>* out)
{
    if (cJSON_IsNull(item)) { out->reset(); return true; }
    if (!object_keys(item, {"date", "min_c", "max_c", "expires_at"})) return false;
    Today value;
    if (!string_value(field(item, "date"), &value.date) ||
        !optional_temperature(field(item, "min_c"), &value.minimum) ||
        !optional_temperature(field(item, "max_c"), &value.maximum) ||
        !integer_value(field(item, "expires_at"), 0, kMaxTime, &value.expires_at)) return false;
    *out = std::move(value);
    return true;
}
}

bool parse_snapshot(const uint8_t* payload, size_t size, Snapshot* result)
{
    if (!payload || !result || size == 0 || size > kMaxPayload) return false;
    const std::string text(reinterpret_cast<const char*>(payload), size);
    if (text.find('\0') != std::string::npos || !valid_utf8(text) || !lexical_check(text)) return false;
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(
        cJSON_ParseWithLengthOpts(text.c_str(), text.size() + 1, nullptr, true), cJSON_Delete);
    if (!root || !object_keys(root.get(), {"version", "location_id", "publisher_id", "revision",
                                           "received_at", "timezone", "current", "today", "source"})) return false;
    Snapshot value;
    int64_t version, received;
    if (!integer_value(field(root.get(), "version"), 1, 1, &version) ||
        !string_value(field(root.get(), "location_id"), &value.location_id) ||
        !string_value(field(root.get(), "publisher_id"), &value.publisher_id) ||
        !string_value(field(root.get(), "source"), &value.source) ||
        !revision_value(field(root.get(), "revision"), &value.revision) ||
        !optional_string(field(root.get(), "timezone"), &value.timezone) ||
        !parse_current(field(root.get(), "current"), &value.current) ||
        !parse_today(field(root.get(), "today"), &value.today)) return false;
    const auto* received_field = field(root.get(), "received_at");
    if (!cJSON_IsNull(received_field)) {
        if (!integer_value(received_field, 0, kMaxTime, &received)) return false;
        value.received_at = received;
    }
    if (!valid_snapshot(value)) return false;
    *result = std::move(value);
    return true;
}
}
