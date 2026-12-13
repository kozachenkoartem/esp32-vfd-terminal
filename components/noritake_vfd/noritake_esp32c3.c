#include "noritake_esp32c3.h"

#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

enum {
    TX_GPIO = GPIO_NUM_3,
    SBUSY_GPIO = GPIO_NUM_4,
    BAUD_RATE = 38400,
    RX_BUFFER_SIZE = 256,
    READY_TIMEOUT_MS = 1000,
    TX_TIMEOUT_MS = 100,
    POLL_MS = 1,
    US_PER_MS = 1000,
};

static bool write_byte(void *context, uint8_t byte)
{
    (void)context;
    const int64_t deadline = esp_timer_get_time() + READY_TIMEOUT_MS * US_PER_MS;
    while (gpio_get_level(SBUSY_GPIO) == 0) {
        if (esp_timer_get_time() >= deadline) return false;
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
    if (uart_write_bytes(UART_NUM_1, &byte, 1) != 1) return false;
    return uart_wait_tx_done(UART_NUM_1, pdMS_TO_TICKS(TX_TIMEOUT_MS)) == ESP_OK;
}

esp_err_t noritake_esp32c3_init(noritake_vfd_t *vfd)
{
    if (vfd == NULL) return ESP_ERR_INVALID_ARG;
    const gpio_config_t busy = {
        .pin_bit_mask = 1ULL << SBUSY_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    const uart_config_t uart = {
        .baud_rate = BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    esp_err_t err = gpio_config(&busy);
    if (err != ESP_OK) return err;
    err = uart_driver_install(UART_NUM_1, RX_BUFFER_SIZE, 0, 0, NULL, 0);
    if (err != ESP_OK) return err;
    err = uart_param_config(UART_NUM_1, &uart);
    if (err == ESP_OK) err = uart_set_pin(UART_NUM_1, TX_GPIO, UART_PIN_NO_CHANGE,
                                          UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err == ESP_OK) err = uart_set_line_inverse(UART_NUM_1, UART_SIGNAL_TXD_INV);
    if (err != ESP_OK) {
        (void)uart_driver_delete(UART_NUM_1);
        return err;
    }
    (void)noritake_init(vfd, write_byte, NULL);
    return ESP_OK;
}
