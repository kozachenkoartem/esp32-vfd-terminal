#include "mqtt_client_id.hpp"

#include <cassert>
#include <cstdint>

int main()
{
    const uint8_t first[] = {0x02, 0x11, 0x22, 0x33, 0x44, 0x55};
    const uint8_t second[] = {0x02, 0x11, 0x22, 0x33, 0x44, 0x56};
    assert(vfd_device::mqtt_client_id(first) == "vfd-021122334455");
    assert(vfd_device::mqtt_client_id(first) == vfd_device::mqtt_client_id(first));
    assert(vfd_device::mqtt_client_id(first) != vfd_device::mqtt_client_id(second));
    return 0;
}
