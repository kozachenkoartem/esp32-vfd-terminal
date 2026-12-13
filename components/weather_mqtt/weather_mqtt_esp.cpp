#include "weather_mqtt_esp.hpp"

#include <cstring>

namespace weather_mqtt {
int EspPort::subscribe(void* client, const std::string& topic)
{
    return esp_mqtt_client_subscribe_single(static_cast<esp_mqtt_client_handle_t>(client), topic.c_str(), 1);
}

void EspEventTap::on_mqtt_event(int32_t event_id, const esp_mqtt_event_t* event)
{
    if (!event) return;
    Event output;
    if (event_id == MQTT_EVENT_CONNECTED) {
        output.kind = Kind::Connected;
        output.generation = generation_.fetch_add(1) + 1;
        output.client = event->client;
    } else if (event_id == MQTT_EVENT_DISCONNECTED) {
        output.kind = Kind::Disconnected;
        output.generation = generation_.load();
    } else if (event_id == MQTT_EVENT_SUBSCRIBED) {
        output.kind = Kind::Suback;
        output.generation = generation_.load();
        output.message_id = event->msg_id;
        output.granted_qos = event->data && event->data_len == 1
            ? static_cast<uint8_t>(event->data[0]) : -1;
    } else if (event_id == MQTT_EVENT_DATA) {
        output.kind = Kind::Data;
        output.generation = generation_.load();
        output.message_id = event->msg_id;
        output.qos = event->qos;
        if (event->topic_len < 0 || event->data_len < 0 || event->total_data_len < 0 ||
            event->current_data_offset < 0 || static_cast<size_t>(event->topic_len) > output.topic.size() ||
            static_cast<size_t>(event->data_len) > output.data.size() ||
            (event->topic_len && !event->topic) || (event->data_len && !event->data) ||
            event->msg_id <= 0 || event->msg_id > 65535) {
            output.kind = Kind::Malformed;
        } else {
            output.topic_size = static_cast<size_t>(event->topic_len);
            output.data_size = static_cast<size_t>(event->data_len);
            output.total_size = static_cast<size_t>(event->total_data_len);
            output.offset = static_cast<size_t>(event->current_data_offset);
            if (output.topic_size) std::memcpy(output.topic.data(), event->topic, output.topic_size);
            if (output.data_size) std::memcpy(output.data.data(), event->data, output.data_size);
        }
    } else return;
    (void)bridge_.on_event(output);
}
}
