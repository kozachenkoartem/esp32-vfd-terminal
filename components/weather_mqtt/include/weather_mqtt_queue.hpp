#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace weather_mqtt {
enum class Kind { Connected, Disconnected, Suback, Data, Malformed };
struct Event {
    Kind kind = Kind::Malformed;
    uint64_t generation = 0;
    void* client = nullptr;
    int message_id = 0;
    int granted_qos = -1;
    int qos = 0;
    size_t topic_size = 0;
    size_t data_size = 0;
    size_t offset = 0;
    size_t total_size = 0;
    std::array<char, 128> topic{};
    std::array<uint8_t, 1024> data{};
};
enum class Take { Empty, Event, Overflow };

// Callback не ожидает mutex; потеря события помечается отдельным атомарным поколением.
class EventQueue {
public:
    bool push(const Event& event);
    Take take(Event* event);
private:
    static constexpr size_t kCapacity = 4;
    std::array<Event, kCapacity> events_{};
    size_t read_ = 0;
    size_t size_ = 0;
    std::mutex mutex_;
    std::atomic<uint64_t> overflow_epoch_{0};
    uint64_t observed_epoch_ = 0;
};
}
