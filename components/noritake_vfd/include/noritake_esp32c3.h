#pragma once

#include "esp_err.h"
#include "noritake_vfd.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Один владелец UART1; дисплей должен быть в известном начальном состоянии. */
esp_err_t noritake_esp32c3_init(noritake_vfd_t *vfd);

#ifdef __cplusplus
}
#endif
