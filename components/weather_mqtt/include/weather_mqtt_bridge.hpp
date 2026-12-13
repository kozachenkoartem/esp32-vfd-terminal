#pragma once

#include "weather_config.hpp"
#include "weather_mqtt_queue.hpp"
#include "weather_session.hpp"

namespace weather_mqtt {
class Port {
public:
    virtual ~Port() = default;
    virtual int subscribe(void* client, const std::string& topic) = 0;
};

// on_event вызывается callback, poll и view — только единственной задачей-владельцем.
class Bridge {
public:
    Bridge(const weather::Config& config, Port& port);
    bool on_event(const Event& event);
    void poll(const weather::TimeContext& clock, uint64_t now_ms);
    weather::View view(const weather::TimeContext& clock);
    bool subscribed() const { return subscribed_; }
private:
    void reset_connection();
    weather::Config config_;
    Port& port_;
    weather::State state_;
    weather::Session session_;
    EventQueue queue_;
    Event event_;
    std::atomic<void*> last_client_{nullptr};
    std::atomic<uint64_t> last_generation_{0};
    std::atomic<uint64_t> last_disconnected_generation_{0};
    void* client_ = nullptr;
    uint64_t generation_ = 0;
    uint64_t last_request_ms_ = 0;
    int pending_id_ = 0;
    bool connected_ = false;
    bool subscribed_ = false;
    bool waiting_retry_ = false;
};
}
