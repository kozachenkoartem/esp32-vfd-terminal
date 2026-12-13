#include "weather_config.hpp"
#include "weather_config_storage.hpp"
#include "weather_device_settings.hpp"

#include <cassert>

using namespace weather;

class FakeStore final : public device_storage::KeyValueStore {
public:
    device_storage::Result get(const std::string&, std::vector<uint8_t>* out) const override
    {
        if (fail_get) return device_storage::Result::Failed;
        if (!present) return device_storage::Result::NotFound;
        *out = bytes;
        return device_storage::Result::Ok;
    }
    device_storage::Result put(const std::string&, const std::vector<uint8_t>& input) override
    {
        ++writes;
        bytes = input; present = true;
        return fail_put ? device_storage::Result::Failed : device_storage::Result::Ok;
    }
    device_storage::Result erase(const std::string&) override { assert(false); return device_storage::Result::Failed; }
    mutable bool fail_get = false;
    bool fail_put = false, present = false;
    int writes = 0;
    std::vector<uint8_t> bytes;
};

int main()
{
    Config value{true, "demo/weather/state", "demo-site", "demo-server", "Etc/UTC", "UTC0"};
    std::vector<uint8_t> bytes;
    assert(encode_config(value, &bytes));
    Config decoded;
    assert(decode_config(bytes, &decoded));
    assert(decoded.enabled && decoded.topic == value.topic && decoded.location_id == value.location_id &&
           decoded.publisher_id == value.publisher_id && decoded.iana_timezone == value.iana_timezone &&
           decoded.posix_timezone == value.posix_timezone);
    auto invalid = value;
    invalid.topic = "demo/+/state";
    assert(!valid_config(invalid));
    invalid = value; invalid.topic = std::string(129, 'a');
    assert(!valid_config(invalid));
    invalid = value; invalid.location_id = "bad id";
    assert(!valid_config(invalid));
    invalid = value; invalid.posix_timezone.clear();
    assert(!valid_config(invalid));
    invalid.iana_timezone.clear();
    assert(valid_config(invalid));
    invalid = value; invalid.iana_timezone = "Etc/UTC\n";
    assert(!valid_config(invalid));
    for (size_t length = 0; length < bytes.size(); ++length) {
        std::vector<uint8_t> truncated(bytes.begin(), bytes.begin() + length);
        Config sentinel; sentinel.topic = "sentinel";
        assert(!decode_config(truncated, &sentinel));
        assert(sentinel.topic == "sentinel");
    }
    auto extra = bytes; extra.push_back(0);
    assert(!decode_config(extra, &decoded));
    auto version = bytes; version[0] = 2;
    assert(!decode_config(version, &decoded));
    auto flag = bytes; flag[1] = 2;
    assert(!decode_config(flag, &decoded));

    FakeStore flash;
    ConfigStore store(flash);
    Config loaded;
    assert(store.load(&loaded) == ConfigResult::Default && !loaded.enabled);
    assert(store.save(value) == ConfigResult::Ok && flash.writes == 1);
    assert(store.load(&loaded) == ConfigResult::Ok && loaded.topic == value.topic);
    flash.fail_put = true;
    assert(store.save(value) == ConfigResult::StorageError && flash.writes == 2);
    flash.fail_put = false;
    assert(store.save(value) == ConfigResult::Latched && flash.writes == 2);
    assert(store.load(&loaded) == ConfigResult::Latched);
    FakeStore corrupt;
    corrupt.present = true;
    corrupt.bytes = {1, 1, 255};
    ConfigStore corrupted(corrupt);
    assert(corrupted.load(&loaded) == ConfigResult::StorageError);
    assert(corrupted.save(value) == ConfigResult::Latched && corrupt.writes == 0);

    FakeStore ui_flash;
    DeviceSettings settings(ui_flash);
    assert(settings.initialize() == ConfigResult::Default);
    assert(settings.status().ready && !settings.status().pending_restart);
    assert(settings.save(value) == ConfigResult::Ok);
    auto status = settings.status();
    assert(status.pending_restart && !status.active.enabled && status.saved.enabled);
    const int writes = ui_flash.writes;
    assert(settings.save(value) == ConfigResult::Ok && ui_flash.writes == writes);
    DeviceSettings restarted(ui_flash);
    assert(restarted.initialize() == ConfigResult::Ok);
    assert(restarted.status().active.enabled && !restarted.status().pending_restart);
    ui_flash.fail_put = true;
    auto modified = value; modified.topic = "demo/weather/alternate";
    assert(restarted.save(modified) == ConfigResult::StorageError);
    assert(restarted.status().storage_error);
    return 0;
}
