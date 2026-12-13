#include "weather_mqtt_queue.hpp"

namespace weather_mqtt {
bool EventQueue::push(const Event& event)
{
    if (!mutex_.try_lock()) {
        overflow_epoch_.fetch_add(1);
        return false;
    }
    if (size_ == kCapacity) {
        overflow_epoch_.fetch_add(1);
        mutex_.unlock();
        return false;
    }
    events_[(read_ + size_) % kCapacity] = event;
    ++size_;
    mutex_.unlock();
    return true;
}

Take EventQueue::take(Event* event)
{
    std::lock_guard<std::mutex> guard(mutex_);
    const uint64_t epoch = overflow_epoch_.load();
    if (epoch != observed_epoch_) {
        read_ = size_ = 0;
        observed_epoch_ = epoch;
        return Take::Overflow;
    }
    if (!event || !size_) return Take::Empty;
    *event = events_[read_];
    read_ = (read_ + 1) % kCapacity;
    --size_;
    return Take::Event;
}
}
