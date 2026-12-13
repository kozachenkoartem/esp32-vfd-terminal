#pragma once

#include <cstdint>
#include <cstddef>
#include <optional>
#include <string>

namespace weather {
struct Current {
    std::optional<int> temperature;
    std::optional<std::string> icon;
    int64_t valid_at = 0;
    int64_t expires_at = 0;
};

struct Today {
    std::string date;
    std::optional<int> minimum;
    std::optional<int> maximum;
    int64_t expires_at = 0;
};

struct Snapshot {
    std::string location_id;
    std::string publisher_id;
    std::string source;
    uint64_t revision = 0;
    std::optional<int64_t> received_at;
    std::optional<std::string> timezone;
    std::optional<Current> current;
    std::optional<Today> today;
};

bool valid_snapshot(const Snapshot& snapshot);
bool parse_snapshot(const uint8_t* payload, size_t size, Snapshot* result);
bool valid_identifier(const std::string& value);
bool valid_utf8(const std::string& value);

enum class FragmentResult { Pending, Complete, Rejected };
struct Fragment {
    const char* topic = nullptr;
    size_t topic_size = 0;
    const uint8_t* data = nullptr;
    size_t data_size = 0;
    size_t offset = 0;
    size_t total_size = 0;
    uint32_t packet_id = 0;
};

// Владеет одной незавершённой доставкой; reset обязателен при разрыве соединения.
class Assembler {
public:
    explicit Assembler(std::string topic);
    FragmentResult push(const Fragment& fragment);
    void reset();
    const uint8_t* payload() const { return payload_; }
    size_t size() const { return completed_size_; }
private:
    static constexpr size_t kMaxPayload = 1024;
    static constexpr size_t kMaxTopic = 128;
    std::string topic_;
    uint8_t payload_[kMaxPayload]{};
    size_t expected_ = 0;
    size_t received_ = 0;
    size_t completed_size_ = 0;
    uint32_t packet_id_ = 0;
    bool active_ = false;
};

struct TimeContext {
    bool trusted = false;
    int64_t utc_seconds = 0;
    uint64_t monotonic_ms = 0;
    bool timezone_verified = false;
    std::string local_date;
    int64_t next_local_midnight = 0;
};

enum class Accept { Applied, Duplicate, Older, Conflict, Invalid, WrongBinding };
enum class Freshness { Missing, UnknownTime, UnknownZone, WrongDate, Fresh, Expired };
struct View {
    Freshness current = Freshness::Missing;
    Freshness today = Freshness::Missing;
    Snapshot snapshot;
};

// Экземпляром владеет одна задача; запись данных и ревизии во flash не выполняется.
class State {
public:
    State(std::string location_id, std::string publisher_id, std::string timezone);
    Accept accept(const Snapshot& snapshot, const TimeContext* clock = nullptr);
    View view(const TimeContext& clock);
private:
    std::string location_id_;
    std::string publisher_id_;
    std::string timezone_;
    std::optional<Snapshot> snapshot_;
    bool current_expired_ = false;
    bool today_expired_ = false;
    bool have_clock_ = false;
    bool monotonic_fault_ = false;
    int64_t reference_seconds_ = 0;
    uint64_t reference_ms_ = 0;
};
}
