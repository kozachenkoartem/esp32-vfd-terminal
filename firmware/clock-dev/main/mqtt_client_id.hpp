#pragma once

#include <cstdint>
#include <string>

namespace vfd_device {
inline std::string mqtt_client_id(const uint8_t (&address)[6])
{
    constexpr char kHex[] = "0123456789abcdef";
    std::string result = "vfd-";
    for (const auto byte : address) {
        result += kHex[byte >> 4];
        result += kHex[byte & 0x0f];
    }
    return result;
}
}
