#include "weather_mqtt_queue.hpp"

#include <cassert>

using namespace weather_mqtt;

int main()
{
    EventQueue queue;
    Event event;
    assert(queue.take(&event) == Take::Empty);
    for (int i = 0; i < 4; ++i) {
        Event input;
        input.kind = Kind::Suback;
        input.message_id = i + 1;
        assert(queue.push(input));
    }
    for (int i = 0; i < 4; ++i) {
        assert(queue.take(&event) == Take::Event);
        assert(event.message_id == i + 1);
    }
    for (int i = 0; i < 4; ++i) assert(queue.push(event));
    assert(!queue.push(event));
    assert(queue.take(&event) == Take::Overflow);
    assert(queue.take(&event) == Take::Empty);
    Event fresh; fresh.kind = Kind::Connected; fresh.generation = 2;
    assert(queue.push(fresh));
    assert(queue.take(&event) == Take::Event && event.generation == 2);
    return 0;
}
