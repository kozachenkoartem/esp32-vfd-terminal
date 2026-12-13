#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { HOME_WIDTH = 140, HOME_HEIGHT = 32, HOME_FRAME_BYTES = 560 };

typedef enum { HOME_CLOCK, HOME_TEMPERATURE, HOME_SMALL, HOME_WEATHER } home_font_id_t;
typedef struct {
    const uint8_t *bitmap;
    uint8_t width, height, advance, baseline;
} home_glyph_t;
typedef struct {
    void *context;
    bool (*glyph)(void *context, home_font_id_t font, const char *key, size_t key_length,
                  home_glyph_t *glyph);
    uint8_t spacing[4];
    uint8_t baseline[4];
} home_fonts_t;
typedef struct {
    unsigned hour, minute, day, month, weekday;
    int current, low, high;
    const char *weather;
    bool time_known, weather_known;
    bool hide_colon;
    bool independent_weather;
    bool current_known, icon_known, low_known, high_known;
} home_data_t;

/* weekday: 0 — понедельник; выходной растр — непрерывный построчный поток. */
bool home_screen_render(uint8_t *frame, size_t size, const home_fonts_t *fonts,
                        const home_data_t *data);

#ifdef __cplusplus
}
#endif
