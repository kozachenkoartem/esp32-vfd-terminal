#include "weather_mqtt_bridge.hpp"

#include <algorithm>
#include <cassert>
#include <string>

using namespace weather_mqtt;

class FakePort final : public Port {
public:
    int subscribe(void* client, const std::string& topic) override
    {
        assert(client == reinterpret_cast<void*>(1));
        assert(topic == "demo/weather/state");
        ++subscribes;
        return next_id++;
    }
    int next_id = 7, subscribes = 0;
};

static Event data_event(const std::string& payload, uint64_t generation)
{
    Event event;
    event.kind = Kind::Data;
    event.generation = generation;
    event.qos = 1;
    const std::string topic = "demo/weather/state";
    event.topic_size = topic.size();
    std::copy(topic.begin(), topic.end(), event.topic.begin());
    event.data_size = event.total_size = payload.size();
    std::copy(payload.begin(), payload.end(), event.data.begin());
    return event;
}

int main()
{
    weather::Config config{true, "demo/weather/state", "demo-site", "demo-server", "Etc/UTC", "UTC0"};
    FakePort port;
    Bridge bridge(config, port);
    const weather::TimeContext clock{true, 1894708860, 0, true, "2030-01-15", 1894752000};
    Event connected; connected.kind = Kind::Connected; connected.generation = 1;
    connected.client = reinterpret_cast<void*>(1);
    assert(bridge.on_event(connected));
    bridge.poll(clock, 0);
    assert(port.subscribes == 1 && !bridge.subscribed());

    const std::string payload = R"({"version":1,"location_id":"demo-site","publisher_id":"demo-server","revision":"42","received_at":1894708800,"timezone":"Etc/UTC","current":{"temperature_c":4,"valid_at":1894708500,"expires_at":1894711200,"icon":"cloud"},"today":{"date":"2030-01-15","min_c":-2,"max_c":7,"expires_at":1894711500},"source":"open-meteo"})";
    Event data = data_event(payload, 1);
    assert(bridge.on_event(data));
    bridge.poll(clock, 1);
    assert(bridge.view(clock).current == weather::Freshness::Missing);
    Event ack; ack.kind = Kind::Suback; ack.generation = 1; ack.message_id = 7; ack.granted_qos = 1;
    assert(bridge.on_event(ack));
    bridge.poll(clock, 2);
    assert(bridge.subscribed());
    assert(bridge.view(clock).current == weather::Freshness::Fresh);

    Event disconnected; disconnected.kind = Kind::Disconnected; disconnected.generation = 1;
    assert(bridge.on_event(disconnected));
    bridge.poll(clock, 3);
    assert(!bridge.subscribed() && bridge.view(clock).current == weather::Freshness::Fresh);
    connected.generation = 2;
    assert(bridge.on_event(connected));
    bridge.poll(clock, 4);
    assert(port.subscribes == 2);
    ack.generation = 2; ack.message_id = 8; ack.granted_qos = 0;
    assert(bridge.on_event(ack));
    bridge.poll(clock, 5);
    assert(!bridge.subscribed());
    bridge.poll(clock, 5005);
    assert(port.subscribes == 3);
    ack.message_id = 9; ack.granted_qos = 1;
    assert(bridge.on_event(ack));
    bridge.poll(clock, 5006);
    assert(bridge.subscribed());

    for (unsigned i = 0; i < 4; ++i) assert(bridge.on_event(data));
    assert(!bridge.on_event(data));
    bridge.poll(clock, 5007);
    assert(!bridge.subscribed() && port.subscribes == 4);
    assert(bridge.view(clock).current == weather::Freshness::Fresh);
    connected.generation = 3;
    assert(bridge.on_event(connected));
    bridge.poll(clock, 5008);
    assert(port.subscribes == 5 && !bridge.subscribed());

    FakePort overflow_port;
    Bridge overflow_before_connect(config, overflow_port);
    Event stale; stale.kind = Kind::Data;
    for (unsigned i = 0; i < 4; ++i) assert(overflow_before_connect.on_event(stale));
    Event lost_connect; lost_connect.kind = Kind::Connected; lost_connect.generation = 1;
    lost_connect.client = reinterpret_cast<void*>(1);
    assert(!overflow_before_connect.on_event(lost_connect));
    overflow_before_connect.poll(clock, 0);
    assert(overflow_port.subscribes == 1 && !overflow_before_connect.subscribed());

    FakePort reconnect_port;
    Bridge overflow_reconnect(config, reconnect_port);
    connected.generation = 1;
    assert(overflow_reconnect.on_event(connected));
    overflow_reconnect.poll(clock, 0);
    for (unsigned i = 0; i < 4; ++i) assert(overflow_reconnect.on_event(stale));
    connected.generation = 2;
    assert(!overflow_reconnect.on_event(connected));
    overflow_reconnect.poll(clock, 1);
    ack.generation = 2; ack.message_id = 8; ack.granted_qos = 1;
    assert(overflow_reconnect.on_event(ack));
    overflow_reconnect.poll(clock, 2);
    assert(overflow_reconnect.subscribed());

    FakePort disconnected_port;
    Bridge overflow_disconnect(config, disconnected_port);
    connected.generation = 1;
    assert(overflow_disconnect.on_event(connected));
    overflow_disconnect.poll(clock, 0);
    for (unsigned i = 0; i < 4; ++i) assert(overflow_disconnect.on_event(stale));
    disconnected.generation = 1;
    assert(!overflow_disconnect.on_event(disconnected));
    overflow_disconnect.poll(clock, 1);
    assert(disconnected_port.subscribes == 1 && !overflow_disconnect.subscribed());
    return 0;
}
