#pragma once

#include "device_storage/kv.hpp"
#include "weather_config.hpp"

namespace weather {
enum class ConfigResult { Ok, Default, Invalid, StorageError, Latched };

// Вызовы сериализует владелец; latch живёт до перезапуска, данные прогноза не сохраняются.
class ConfigStore {
public:
    explicit ConfigStore(device_storage::KeyValueStore& storage) : storage_(storage) {}
    ConfigResult load(Config* result);
    ConfigResult save(const Config& value);
private:
    device_storage::KeyValueStore& storage_;
    bool fault_ = false;
};
}
