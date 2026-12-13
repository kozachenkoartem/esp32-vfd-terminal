#include "weather_mqtt_esp.hpp"

#include <cassert>
#include <string>

using namespace weather_mqtt;

class FakePort final : public Port {
public:
    int subscribe(void* client, const std::string& topic) override
    {
        assert(client == reinterpret_cast<void*>(1) && topic == "demo/weather/state");
        ++subscribes;
        return 7;
    }
    int subscribes = 0;
};

class FakeSdk final : public device_mqtt::EspMqttSdk {
public:
    esp_mqtt_client_handle_t init(const esp_mqtt_client_config_t&) override { return reinterpret_cast<void*>(1); }
    esp_err_t register_event(esp_mqtt_client_handle_t, esp_mqtt_event_id_t,
                             device_mqtt::EspMqttEventHandler callback, void* context) override
    { handler = callback; argument = context; return ESP_OK; }
    esp_err_t unregister_event(esp_mqtt_client_handle_t, esp_mqtt_event_id_t,
                               device_mqtt::EspMqttEventHandler) override { return ESP_OK; }
    esp_err_t start(esp_mqtt_client_handle_t) override { return ESP_OK; }
    esp_err_t destroy(esp_mqtt_client_handle_t) override { return ESP_OK; }
    int enqueue(esp_mqtt_client_handle_t, const char*, const char*, int, int, int, bool) override { return 1; }
    void emit(int32_t id, esp_mqtt_event_t* event) { handler(argument, nullptr, id, event); }
    device_mqtt::EspMqttEventHandler handler = nullptr;
    void* argument = nullptr;
};

class FakeListener final : public device_mqtt::MqttPort::Listener {
public:
    void on_connected() override { ++connections; }
    void on_disconnected() override {}
    void on_error(device_mqtt::Error) override {}
    void on_published(int) override {}
    void on_deleted(int) override {}
    int connections = 0;
};

int main()
{
    weather::Config config{true, "demo/weather/state", "demo-site", "demo-server", "Etc/UTC", "UTC0"};
    FakePort port;
    Bridge bridge(config, port);
    EspEventTap tap(bridge);
    FakeSdk sdk;
    FakeListener listener;
    device_mqtt::EspMqttPort shared_port(sdk);
    device_mqtt::Config native{};
    native.lwt_topic = "demo/status";
    native.lwt_payload = "offline";
    assert(shared_port.set_event_tap(&tap));
    assert(shared_port.start(native, listener) == device_mqtt::StartResult::Accepted);
    esp_mqtt_event_t event{};
    event.client = reinterpret_cast<void*>(1);
    sdk.emit(MQTT_EVENT_CONNECTED, &event);
    const weather::TimeContext clock{true, 1894708860, 0, true, "2030-01-15", 1894752000};
    bridge.poll(clock, 0);
    assert(port.subscribes == 1 && listener.connections == 1);

    std::string topic = "demo/weather/state";
    std::string payload = R"({"version":1,"location_id":"demo-site","publisher_id":"demo-server","revision":"42","received_at":1894708800,"timezone":"Etc/UTC","current":{"temperature_c":4,"valid_at":1894708500,"expires_at":1894711200,"icon":"cloud"},"today":{"date":"2030-01-15","min_c":-2,"max_c":7,"expires_at":1894711500},"source":"open-meteo"})";
    const int split = static_cast<int>(payload.size() / 2);
    event.topic = topic.data(); event.topic_len = static_cast<int>(topic.size());
    event.data = payload.data(); event.data_len = split;
    event.total_data_len = static_cast<int>(payload.size()); event.current_data_offset = 0;
    event.msg_id = 25; event.qos = 1;
    sdk.emit(MQTT_EVENT_DATA, &event);
    event.topic = nullptr; event.topic_len = 0; event.data += split;
    event.data_len = static_cast<int>(payload.size()) - split; event.current_data_offset = split;
    sdk.emit(MQTT_EVENT_DATA, &event);
    bridge.poll(clock, 1);
    assert(bridge.view(clock).current == weather::Freshness::Missing);
    char granted = 1;
    event.msg_id = 7; event.data = &granted; event.data_len = 1;
    sdk.emit(MQTT_EVENT_SUBSCRIBED, &event);
    bridge.poll(clock, 2);
    assert(bridge.subscribed() && bridge.view(clock).current == weather::Freshness::Fresh);

    const std::string previous_revision = "\"revision\":\"42\"";
    payload.replace(payload.find(previous_revision), previous_revision.size(), "\"revision\":\"43\"");
    event.topic = topic.data(); event.topic_len = static_cast<int>(topic.size());
    event.data = payload.data(); event.data_len = split; event.total_data_len = static_cast<int>(payload.size());
    event.current_data_offset = 0; event.msg_id = 25; event.qos = 1;
    sdk.emit(MQTT_EVENT_DATA, &event);
    event.topic = nullptr; event.topic_len = 0; event.data += split;
    event.data_len = static_cast<int>(payload.size()) - split; event.current_data_offset = split; event.msg_id = 26;
    sdk.emit(MQTT_EVENT_DATA, &event);
    bridge.poll(clock, 3);
    assert(bridge.view(clock).snapshot.revision == 42);

    sdk.emit(MQTT_EVENT_DISCONNECTED, &event);
    bridge.poll(clock, 4);
    assert(!bridge.subscribed() && bridge.view(clock).current == weather::Freshness::Fresh);
    return 0;
}
