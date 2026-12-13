#include "weather_device_settings.hpp"

namespace weather {
namespace {
bool equal(const Config& a, const Config& b)
{
    return a.enabled == b.enabled && a.topic == b.topic && a.location_id == b.location_id &&
           a.publisher_id == b.publisher_id && a.iana_timezone == b.iana_timezone &&
           a.posix_timezone == b.posix_timezone;
}
}

ConfigResult DeviceSettings::initialize()
{
    std::lock_guard<std::mutex> guard(mutex_);
    if (initialized_) return ConfigResult::Latched;
    initialized_ = true;
    Config loaded;
    const auto result = store_.load(&loaded);
    if (result != ConfigResult::Ok && result != ConfigResult::Default) {
        status_.storage_error = true;
        return result;
    }
    status_.active = loaded;
    status_.saved = loaded;
    status_.ready = true;
    return result;
}

ConfigResult DeviceSettings::save(const Config& value)
{
    std::lock_guard<std::mutex> guard(mutex_);
    if (!status_.ready || status_.storage_error) return ConfigResult::Latched;
    if (equal(status_.saved, value)) return ConfigResult::Ok;
    const auto result = store_.save(value);
    if (result == ConfigResult::StorageError || result == ConfigResult::Latched) status_.storage_error = true;
    if (result == ConfigResult::Ok) {
        status_.saved = value;
        status_.pending_restart = !equal(status_.active, value);
    }
    return result;
}

ConfigStatus DeviceSettings::status() const
{
    std::lock_guard<std::mutex> guard(mutex_);
    return status_;
}
}
