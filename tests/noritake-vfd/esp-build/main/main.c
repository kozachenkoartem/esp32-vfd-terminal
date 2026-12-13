#include "noritake_esp32c3.h"

void app_main(void)
{
    static noritake_vfd_t vfd;
    (void)noritake_esp32c3_init(&vfd);
}
