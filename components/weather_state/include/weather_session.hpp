#pragma once

#include "weather_state.hpp"

namespace weather {
enum class SessionResult {
    Pending, Applied, Duplicate, Older, Conflict, Invalid, Rejected, Ignored,
};

// Входные события обрабатывает один владелец, вне callback сетевой библиотеки.
class Session {
public:
    Session(State& destination, std::string topic, std::string location_id,
            std::string publisher_id, std::string timezone);
    bool connected(uint64_t generation);
    bool restart_subscription(uint64_t generation);
    void set_time_context(const TimeContext& clock);
    void disconnected(uint64_t generation);
    bool subscription_sent(uint64_t generation, int message_id);
    SessionResult subscription_ack(uint64_t generation, int message_id, int granted_qos);
    SessionResult fragment(uint64_t generation, const Fragment& fragment);
private:
    State& destination_;
    std::string location_id_, publisher_id_, timezone_;
    State pending_;
    Assembler assembler_;
    uint64_t generation_ = 0;
    int subscription_id_ = 0;
    bool connected_ = false;
    bool subscribed_ = false;
    std::optional<TimeContext> time_context_;
};
}
