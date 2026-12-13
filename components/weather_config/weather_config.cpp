#include "weather_config.hpp"
#include "weather_state.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace weather {
namespace {
constexpr uint8_t kVersion = 1;
constexpr size_t kMaxTopic = 128;
constexpr size_t kMaxTimezone = 64;
constexpr size_t kMaxPosixTimezone = 128;

bool printable(const std::string& value)
{
    return std::all_of(value.begin(), value.end(), [](unsigned char c) { return c >= 0x21 && c <= 0x7e; });
}

bool topic_ok(const std::string& value)
{
    return value.size() <= kMaxTopic && value.find_first_of("+#") == std::string::npos &&
           std::none_of(value.begin(), value.end(), [](unsigned char c) { return c < 0x20 || c == 0x7f; }) &&
           valid_utf8(value);
}

bool zone_ok(const std::string& value, size_t limit)
{ return value.size() <= limit && printable(value); }
}

bool valid_config(const Config& value)
{
    if (!topic_ok(value.topic) || !zone_ok(value.iana_timezone, kMaxTimezone) ||
        !zone_ok(value.posix_timezone, kMaxPosixTimezone) ||
        (!value.location_id.empty() && !valid_identifier(value.location_id)) ||
        (!value.publisher_id.empty() && !valid_identifier(value.publisher_id))) return false;
    if (value.iana_timezone.empty() != value.posix_timezone.empty()) return false;
    if (value.enabled && (value.topic.empty() || value.location_id.empty() || value.publisher_id.empty())) return false;
    return true;
}

bool encode_config(const Config& value, std::vector<uint8_t>* result)
{
    if (!result || !valid_config(value)) return false;
    std::vector<uint8_t> encoded{kVersion, static_cast<uint8_t>(value.enabled ? 1 : 0)};
    const std::array<const std::string*, 5> fields{&value.topic, &value.location_id, &value.publisher_id,
                                                   &value.iana_timezone, &value.posix_timezone};
    for (const auto* field : fields) {
        encoded.push_back(static_cast<uint8_t>(field->size()));
        encoded.insert(encoded.end(), field->begin(), field->end());
    }
    *result = std::move(encoded);
    return true;
}

bool decode_config(const std::vector<uint8_t>& bytes, Config* result)
{
    if (!result || bytes.size() < 7 || bytes[0] != kVersion || bytes[1] > 1) return false;
    Config decoded;
    decoded.enabled = bytes[1] != 0;
    const std::array<std::string*, 5> fields{&decoded.topic, &decoded.location_id, &decoded.publisher_id,
                                              &decoded.iana_timezone, &decoded.posix_timezone};
    size_t position = 2;
    for (auto* field : fields) {
        if (position == bytes.size()) return false;
        const size_t length = bytes[position++];
        if (length > bytes.size() - position) return false;
        field->assign(bytes.begin() + position, bytes.begin() + position + length);
        position += length;
    }
    if (position != bytes.size() || !valid_config(decoded)) return false;
    *result = std::move(decoded);
    return true;
}
}
