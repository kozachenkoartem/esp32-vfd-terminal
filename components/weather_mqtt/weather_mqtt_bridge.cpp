#include "weather_mqtt_bridge.hpp"

namespace weather_mqtt {
namespace {
constexpr uint64_t kRetryMs = 5000;
constexpr unsigned kEventBudget = 8;
}

Bridge::Bridge(const weather::Config& config, Port& port)
    : config_(config), port_(port), state_(config.location_id, config.publisher_id, config.iana_timezone),
      session_(state_, config.topic, config.location_id, config.publisher_id, config.iana_timezone) {}

bool Bridge::on_event(const Event& event)
{
    if (event.kind == Kind::Connected && event.client) {
        last_client_.store(event.client);
        last_generation_.store(event.generation);
    } else if (event.kind == Kind::Disconnected) last_disconnected_generation_.store(event.generation);
    return queue_.push(event);
}

void Bridge::reset_connection()
{
    if (connected_) session_.disconnected(generation_);
    connected_ = false;
    subscribed_ = false;
    pending_id_ = 0;
    waiting_retry_ = false;
}

void Bridge::poll(const weather::TimeContext& clock, uint64_t now_ms)
{
    if (!config_.enabled || !weather::valid_config(config_)) return;
    session_.set_time_context(clock);
    for (unsigned budget = 0; budget < kEventBudget; ++budget) {
        const auto taken = queue_.take(&event_);
        if (taken == Take::Empty) break;
        if (taken == Take::Overflow) {
            const auto latest = last_generation_.load();
            if (latest && last_disconnected_generation_.load() >= latest) reset_connection();
            else if (latest > generation_) {
                client_ = last_client_.load();
                if (client_ && session_.connected(latest)) {
                    generation_ = latest;
                    connected_ = true;
                }
            } else if (connected_) (void)session_.restart_subscription(generation_);
            subscribed_ = false;
            pending_id_ = 0;
            waiting_retry_ = false;
            break;
        }
        if (event_.kind == Kind::Connected) {
            if (!event_.client || !session_.connected(event_.generation)) continue;
            client_ = event_.client;
            generation_ = event_.generation;
            connected_ = true;
            subscribed_ = false;
            pending_id_ = 0;
            waiting_retry_ = false;
        } else if (event_.kind == Kind::Disconnected && event_.generation == generation_) {
            reset_connection();
        } else if (connected_ && event_.generation == generation_ && event_.kind == Kind::Suback) {
            const auto outcome = session_.subscription_ack(generation_, event_.message_id, event_.granted_qos);
            if (event_.message_id == pending_id_ && outcome != weather::SessionResult::Ignored) {
                pending_id_ = 0;
                subscribed_ = event_.granted_qos == 1;
                waiting_retry_ = !subscribed_;
                last_request_ms_ = now_ms;
            }
        } else if (connected_ && event_.generation == generation_ && event_.kind == Kind::Data && event_.qos == 1) {
            (void)session_.fragment(generation_, {event_.topic_size ? event_.topic.data() : nullptr,
                event_.topic_size, event_.data_size ? event_.data.data() : nullptr, event_.data_size,
                event_.offset, event_.total_size, static_cast<uint32_t>(event_.message_id)});
        } else if (connected_ && event_.generation == generation_ &&
                   (event_.kind == Kind::Malformed || (event_.kind == Kind::Data && event_.qos != 1))) {
            (void)session_.fragment(generation_, {});
        }
    }
    const bool due = !waiting_retry_ || (now_ms >= last_request_ms_ && now_ms - last_request_ms_ >= kRetryMs);
    if (connected_ && !subscribed_ && due) {
        if (pending_id_) {
            (void)session_.restart_subscription(generation_);
            pending_id_ = 0;
            waiting_retry_ = false;
        } else {
            const int id = port_.subscribe(client_, config_.topic);
            pending_id_ = session_.subscription_sent(generation_, id) ? id : 0;
            waiting_retry_ = true;
            last_request_ms_ = now_ms;
        }
    }
    (void)state_.view(clock);
}

weather::View Bridge::view(const weather::TimeContext& clock) { return state_.view(clock); }
}
