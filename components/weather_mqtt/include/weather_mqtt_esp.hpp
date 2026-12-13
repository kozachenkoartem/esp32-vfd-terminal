#pragma once

#include "device_mqtt/client.hpp"
#include "weather_mqtt_bridge.hpp"

namespace weather_mqtt {
class EspPort final : public Port {
public:
    int subscribe(void* client, const std::string& topic) override;
};

// Экземпляр и Bridge должны существовать до аппаратной перезагрузки устройства.
class EspEventTap final : public device_mqtt::EspMqttEventTap {
public:
    explicit EspEventTap(Bridge& bridge) : bridge_(bridge) {}
    void on_mqtt_event(int32_t event_id, const esp_mqtt_event_t* event) override;
private:
    Bridge& bridge_;
    std::atomic<uint64_t> generation_{0};
};
}
