#include "weather_session.hpp"

#include <utility>

namespace weather {
namespace {
SessionResult translate(Accept value)
{
    switch (value) {
    case Accept::Applied: return SessionResult::Applied;
    case Accept::Duplicate: return SessionResult::Duplicate;
    case Accept::Older: return SessionResult::Older;
    case Accept::Conflict: return SessionResult::Conflict;
    case Accept::Invalid: return SessionResult::Invalid;
    case Accept::WrongBinding: return SessionResult::Rejected;
    }
    return SessionResult::Rejected;
}
}

Session::Session(State& destination, std::string topic, std::string location_id,
                 std::string publisher_id, std::string timezone)
    : destination_(destination), location_id_(std::move(location_id)),
      publisher_id_(std::move(publisher_id)), timezone_(std::move(timezone)),
      pending_(location_id_, publisher_id_, timezone_), assembler_(std::move(topic)) {}

bool Session::connected(uint64_t generation)
{
    if (!generation || generation <= generation_) return false;
    generation_ = generation;
    connected_ = true;
    subscribed_ = false;
    subscription_id_ = 0;
    assembler_.reset();
    pending_ = State(location_id_, publisher_id_, timezone_);
    return true;
}

bool Session::restart_subscription(uint64_t generation)
{
    if (!connected_ || generation != generation_) return false;
    subscribed_ = false;
    subscription_id_ = 0;
    assembler_.reset();
    pending_ = State(location_id_, publisher_id_, timezone_);
    return true;
}

void Session::set_time_context(const TimeContext& clock) { time_context_ = clock; }

void Session::disconnected(uint64_t generation)
{
    if (!connected_ || generation != generation_) return;
    connected_ = false;
    subscribed_ = false;
    subscription_id_ = 0;
    assembler_.reset();
    pending_ = State(location_id_, publisher_id_, timezone_);
}

bool Session::subscription_sent(uint64_t generation, int message_id)
{
    if (!connected_ || generation != generation_ || message_id <= 0 || subscription_id_ || subscribed_) return false;
    subscription_id_ = message_id;
    return true;
}

SessionResult Session::subscription_ack(uint64_t generation, int message_id, int granted_qos)
{
    if (!connected_ || generation != generation_ || message_id <= 0 || message_id != subscription_id_)
        return SessionResult::Ignored;
    if (granted_qos != 1) {
        subscription_id_ = 0;
        assembler_.reset();
        pending_ = State(location_id_, publisher_id_, timezone_);
        return SessionResult::Rejected;
    }
    subscribed_ = true;
    subscription_id_ = 0;
    const View waiting = pending_.view({});
    if (!waiting.snapshot.revision) return SessionResult::Pending;
    return translate(destination_.accept(waiting.snapshot, time_context_ ? &*time_context_ : nullptr));
}

SessionResult Session::fragment(uint64_t generation, const Fragment& fragment)
{
    if (!connected_ || generation != generation_ || (!subscribed_ && !subscription_id_))
        return SessionResult::Ignored;
    const auto assembled = assembler_.push(fragment);
    if (assembled == FragmentResult::Pending) return SessionResult::Pending;
    if (assembled == FragmentResult::Rejected) return SessionResult::Rejected;
    Snapshot candidate;
    if (!parse_snapshot(assembler_.payload(), assembler_.size(), &candidate)) return SessionResult::Invalid;
    const auto* clock = time_context_ ? &*time_context_ : nullptr;
    const auto result = subscribed_ ? destination_.accept(candidate, clock) : pending_.accept(candidate, clock);
    if (!subscribed_ && result == Accept::Applied) return SessionResult::Pending;
    return translate(result);
}
}
