#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "noritake_esp32c3.h"

enum {
    VFD_SBUSY = GPIO_NUM_4,
    WIDTH = NORITAKE_WIDTH,
    BANDS = NORITAKE_BANDS,
    TEST_COLON_X = 31,
    TEST_COLON_WIDTH = 4,
    BLINK_INTERVAL = 36,
    BLINK_CYCLES = 4,
};

static noritake_vfd_t vfd;
static uint8_t test_frame[NORITAKE_FRAME_BYTES];
static bool test_frame_ready;

static bool send_pattern(void)
{
    /* Рамка и асимметричная сетка показывают сохранение содержимого. */
    for (unsigned x = 0; x < WIDTH; ++x) {
        for (unsigned band = 0; band < BANDS; ++band) {
            uint8_t pixels = (x == 0 || x == WIDTH - 1 || x % 20 == 0) ? 0xff : 0;
            if (band == 0) pixels |= 0x80;
            if (band == BANDS - 1) pixels |= 0x01;
            if (band == 1 && x >= 10 && x < 60) pixels |= 0x10;
            if (x >= TEST_COLON_X && x < TEST_COLON_X + TEST_COLON_WIDTH && band < 2) pixels |= 0x07;
            test_frame[x * BANDS + band] = pixels;
        }
    }
    test_frame_ready = true;
    return noritake_show_frame(&vfd, test_frame, sizeof(test_frame)) == NORITAKE_OK;
}

static bool toggle_test_colon(void)
{
    if (!test_frame_ready) return false;
    for (unsigned x = TEST_COLON_X; x < TEST_COLON_X + TEST_COLON_WIDTH; ++x) {
        test_frame[x * BANDS] ^= 0x07;
        test_frame[x * BANDS + 1] ^= 0x07;
    }
    return noritake_show_columns(&vfd, test_frame, sizeof(test_frame),
                                 TEST_COLON_X, TEST_COLON_WIDTH) == NORITAKE_OK;
}

/* Проверочная команда использует тот же побайтовый транспорт и защёлку ошибки. */
static bool send_probe(const uint8_t *bytes, size_t count)
{
    if (vfd.fault) return false;
    for (size_t i = 0; i < count; ++i) {
        if (!vfd.write_byte(vfd.context, bytes[i])) {
            vfd.fault = true;
            return false;
        }
    }
    return true;
}

static bool select_test_window(void)
{
    static const uint8_t define[] = {0x1f, 0x28, 0x77, 0x02, 1, 1,
                                      TEST_COLON_X, 0, 0, 0, TEST_COLON_WIDTH, 0, BANDS, 0};
    static const uint8_t select[] = {0x1f, 0x28, 0x77, 0x01, 1};
    return send_probe(define, sizeof(define)) && send_probe(select, sizeof(select));
}

static bool blink_test_window(void)
{
    static const uint8_t command[] = {0x1f, 0x28, 0x61, 0x11, 1,
                                       BLINK_INTERVAL, BLINK_INTERVAL, BLINK_CYCLES};
    return send_probe(command, sizeof(command));
}

static bool select_base_window(void)
{
    static const uint8_t command[] = {0x1f, 0x28, 0x77, 0x01, 0};
    return send_probe(command, sizeof(command));
}

static void print_help(void)
{
    puts("1..8 brightness | f test frame | p partial colon | w window | b blink | r base");
    puts("s power save | o power on | d dots off | h help");
    puts("Enter one command per line. No automatic display commands at startup.");
}

void app_main(void)
{
    ESP_ERROR_CHECK(noritake_esp32c3_init(&vfd));

    print_help();
    for (;;) {
        int c = getchar();
        if (c == EOF) {
            clearerr(stdin);
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        if (c == '\r' || c == '\n') continue;
        if (c == 'h') {
            print_help();
            continue;
        }
        if (vfd.fault) {
            puts("FAULT: no further VFD commands; inspect wiring and power-cycle display and ESP32.");
            continue;
        }

        if (!((c >= '1' && c <= '8') || c == 's' || c == 'o' || c == 'd' || c == 'f' ||
              c == 'p' || c == 'w' || c == 'b' || c == 'r')) {
            puts("Unknown command; use h.");
            continue;
        }
        int64_t started = esp_timer_get_time();
        bool ok;
        if (c >= '1' && c <= '8') ok = noritake_set_brightness(&vfd, (unsigned)(c - '0')) == NORITAKE_OK;
        else if (c == 's') ok = noritake_power_save(&vfd) == NORITAKE_OK;
        else if (c == 'o') ok = noritake_power_on(&vfd) == NORITAKE_OK;
        else if (c == 'd') ok = noritake_all_dots_off(&vfd) == NORITAKE_OK;
        else if (c == 'f') ok = send_pattern();
        else if (c == 'p') ok = toggle_test_colon();
        else if (c == 'w') ok = select_test_window();
        else if (c == 'b') ok = blink_test_window();
        else ok = select_base_window();
        int64_t elapsed = esp_timer_get_time() - started;
        printf("command=%c sent=%s tx_us=%" PRId64 " sbusy=%d\n",
               c, ok ? "yes" : "no", elapsed, gpio_get_level(VFD_SBUSY));
        if (!ok) puts("FAULT: stop; inspect wiring and power-cycle display and ESP32.");
    }
}
