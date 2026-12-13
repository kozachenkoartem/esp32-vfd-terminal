#include "weather_config_storage.hpp"

#include <utility>

namespace weather {
namespace {
constexpr char kConfigKey[] = "weather_cfg";
}

ConfigResult ConfigStore::load(Config* result)
{
    if (!result) return ConfigResult::Invalid;
    if (fault_) return ConfigResult::Latched;
    std::vector<uint8_t> bytes;
    const auto status = storage_.get(kConfigKey, &bytes);
    if (status == device_storage::Result::NotFound) {
        *result = Config{};
        return ConfigResult::Default;
    }
    Config decoded;
    if (status != device_storage::Result::Ok || !decode_config(bytes, &decoded)) {
        fault_ = true;
        return ConfigResult::StorageError;
    }
    *result = std::move(decoded);
    return ConfigResult::Ok;
}

ConfigResult ConfigStore::save(const Config& value)
{
    if (fault_) return ConfigResult::Latched;
    std::vector<uint8_t> encoded;
    if (!encode_config(value, &encoded)) return ConfigResult::Invalid;
    if (storage_.put(kConfigKey, encoded) != device_storage::Result::Ok) {
        fault_ = true;
        return ConfigResult::StorageError;
    }
    std::vector<uint8_t> observed;
    if (storage_.get(kConfigKey, &observed) != device_storage::Result::Ok || observed != encoded) {
        fault_ = true;
        return ConfigResult::StorageError;
    }
    return ConfigResult::Ok;
}
}
