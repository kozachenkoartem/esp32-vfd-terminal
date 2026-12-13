#pragma once

#include "weather_config_storage.hpp"

#include <mutex>

namespace weather {
struct ConfigStatus {
    Config active;
    Config saved;
    bool ready = false;
    bool pending_restart = false;
    bool storage_error = false;
};

class DeviceSettings {
public:
    explicit DeviceSettings(device_storage::KeyValueStore& storage) : store_(storage) {}
    ConfigResult initialize();
    ConfigResult save(const Config& value);
    ConfigStatus status() const;
private:
    ConfigStore store_;
    mutable std::mutex mutex_;
    ConfigStatus status_;
    bool initialized_ = false;
};
}
