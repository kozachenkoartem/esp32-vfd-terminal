#include "weather_state.hpp"

#include <cstring>
#include <utility>

namespace weather {
Assembler::Assembler(std::string topic) : topic_(std::move(topic)) {}

void Assembler::reset()
{
    active_ = false;
    expected_ = 0;
    received_ = 0;
    completed_size_ = 0;
    packet_id_ = 0;
}

FragmentResult Assembler::push(const Fragment& fragment)
{
    completed_size_ = 0;
    if (topic_.empty() || topic_.size() > kMaxTopic || topic_.find_first_of("+#") != std::string::npos ||
        topic_.find('\0') != std::string::npos || fragment.total_size == 0 ||
        fragment.total_size > kMaxPayload || (fragment.data_size && !fragment.data) ||
        (fragment.topic_size && !fragment.topic)) {
        reset();
        return FragmentResult::Rejected;
    }
    const bool has_topic = fragment.topic_size != 0;
    const bool topic_matches = has_topic && fragment.topic_size == topic_.size() &&
        std::memcmp(fragment.topic, topic_.data(), topic_.size()) == 0;
    if (fragment.offset == 0 && (!active_ || has_topic)) {
        reset();
        if (!topic_matches) return FragmentResult::Rejected;
        active_ = true;
        expected_ = fragment.total_size;
        packet_id_ = fragment.packet_id;
    } else if (!active_ || (has_topic && !topic_matches)) {
        reset();
        return FragmentResult::Rejected;
    }
    if (fragment.total_size != expected_ || fragment.offset != received_ || fragment.packet_id != packet_id_ ||
        fragment.data_size > expected_ - received_) {
        reset();
        return FragmentResult::Rejected;
    }
    if (fragment.data_size) std::memcpy(payload_ + received_, fragment.data, fragment.data_size);
    received_ += fragment.data_size;
    if (received_ != expected_) return FragmentResult::Pending;
    completed_size_ = received_;
    active_ = false;
    return FragmentResult::Complete;
}
}
