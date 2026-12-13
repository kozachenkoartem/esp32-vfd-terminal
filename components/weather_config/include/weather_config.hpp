#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace weather {
struct Config {
    bool enabled = false;
    std::string topic;
    std::string location_id;
    std::string publisher_id;
    std::string iana_timezone;
    std::string posix_timezone;
};

bool valid_config(const Config& value);
bool encode_config(const Config& value, std::vector<uint8_t>* result);
bool decode_config(const std::vector<uint8_t>& bytes, Config* result);
}
