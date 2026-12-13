#include "weather_state.hpp"

namespace weather {
bool valid_utf8(const std::string& value)
{
    for (size_t i = 0; i < value.size();) {
        const auto first = static_cast<uint8_t>(value[i]);
        if (first < 0x80) { ++i; continue; }
        const size_t count = first >= 0xc2 && first <= 0xdf ? 2 :
                             first >= 0xe0 && first <= 0xef ? 3 :
                             first >= 0xf0 && first <= 0xf4 ? 4 : 0;
        if (!count || count > value.size() - i) return false;
        const auto second = static_cast<uint8_t>(value[i + 1]);
        if ((second & 0xc0) != 0x80 || (first == 0xe0 && second < 0xa0) ||
            (first == 0xed && second >= 0xa0) || (first == 0xf0 && second < 0x90) ||
            (first == 0xf4 && second >= 0x90)) return false;
        for (size_t j = 2; j < count; ++j)
            if ((static_cast<uint8_t>(value[i + j]) & 0xc0) != 0x80) return false;
        i += count;
    }
    return true;
}
}
