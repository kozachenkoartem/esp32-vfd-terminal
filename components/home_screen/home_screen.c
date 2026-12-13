#include "home_screen.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    uint8_t *frame;
    const home_fonts_t *fonts;
    bool ok;
    bool hide_clock_colon;
} canvas_t;

static size_t key_length(unsigned char first)
{
    if (first < 0x80) return 1;
    if (first >= 0xc2 && first <= 0xdf) return 2;
    if (first >= 0xe0 && first <= 0xef) return 3;
    if (first >= 0xf0 && first <= 0xf4) return 4;
    return 0;
}

static bool lookup(canvas_t *c, home_font_id_t font, const char *key, size_t len,
                   home_glyph_t *glyph)
{
    static const uint8_t missing_clock[30] = {[13] = 0x0f, [14] = 0xff};
    if (font == HOME_CLOCK && len == 1 && key[0] == '-') {
        *glyph = (home_glyph_t){missing_clock, 12, 20, 12, 0};
        return true;
    }
    if (!c->fonts->glyph(c->fonts->context, font, key, len, glyph) ||
        glyph->bitmap == NULL) {
        c->ok = false;
        return false;
    }
    return true;
}

static void pixel(canvas_t *c, int x, int y)
{
    if (x < 0 || x >= HOME_WIDTH || y < 0 || y >= HOME_HEIGHT) {
        c->ok = false;
        return;
    }
    unsigned bit = (unsigned)y * HOME_WIDTH + (unsigned)x;
    c->frame[bit / 8] |= (uint8_t)(0x80u >> (bit % 8));
}

static void draw_glyph(canvas_t *c, home_font_id_t font, const home_glyph_t *glyph,
                       int x, int y)
{
    y += (int)c->fonts->baseline[font] - glyph->baseline;
    for (unsigned row = 0; row < glyph->height; ++row) {
        for (unsigned col = 0; col < glyph->width; ++col) {
            unsigned bit = row * glyph->width + col;
            if (glyph->bitmap[bit / 8] & (0x80u >> (bit % 8))) {
                pixel(c, x + (int)col, y + (int)row);
            }
        }
    }
}

static int text(canvas_t *c, home_font_id_t font, const char *value, int x, int y, bool draw)
{
    int pen = 0, extent = 0;
    bool first = true;
    while (*value && c->ok) {
        size_t length = key_length((unsigned char)*value);
        if (length == 0 || strlen(value) < length) { c->ok = false; break; }
        home_glyph_t glyph;
        if (!lookup(c, font, value, length, &glyph)) break;
        if (!first) pen += c->fonts->spacing[font];
        if (pen + glyph.width > extent) extent = pen + glyph.width;
        if (draw && !(c->hide_clock_colon && font == HOME_CLOCK && length == 1 && *value == ':'))
            draw_glyph(c, font, &glyph, x + pen, y);
        pen += glyph.advance;
        value += length;
        first = false;
    }
    return pen > extent ? pen : extent;
}

static void line(canvas_t *c, int x0, int y0, int x1, int y1)
{
    int dx = x1 >= x0 ? x1 - x0 : x0 - x1;
    int dy = y1 >= y0 ? y0 - y1 : y1 - y0;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, error = dx + dy;
    for (;;) {
        pixel(c, x0, y0);
        if (x0 == x1 && y0 == y1) break;
        int doubled = 2 * error;
        if (doubled >= dy) { error += dy; x0 += sx; }
        if (doubled <= dx) { error += dx; y0 += sy; }
    }
}

bool home_screen_render(uint8_t *frame, size_t size, const home_fonts_t *fonts,
                        const home_data_t *data)
{
    static const char *const weekdays[] = {"ПН", "ВТ", "СР", "ЧТ", "ПТ", "СБ", "ВС"};
    const bool current_known = data && (data->independent_weather ? data->current_known : data->weather_known);
    const bool icon_known = data && (data->independent_weather ? data->icon_known : data->weather_known);
    const bool low_known = data && (data->independent_weather ? data->low_known : data->weather_known);
    const bool high_known = data && (data->independent_weather ? data->high_known : data->weather_known);
    if (!frame || size != HOME_FRAME_BYTES || !fonts || !fonts->glyph || !data ||
        (data->time_known && (data->hour > 23 || data->minute > 59 || data->day < 1 ||
        data->day > 31 || data->month < 1 || data->month > 12 || data->weekday > 6)) ||
        (icon_known && !data->weather) ||
        (current_known && (data->current < -99 || data->current > 99)) ||
        (low_known && (data->low < -99 || data->low > 99)) ||
        (high_known && (data->high < -99 || data->high > 99))) return false;
    memset(frame, 0, size);
    canvas_t c = {.frame = frame, .fonts = fonts, .ok = true,
                  .hide_clock_colon = data->time_known && data->hide_colon};
    char clock[6], date[16], current[5], low[5], high[5];
    int lo = low_known ? data->low : 0, hi = high_known ? data->high : 0;
    if (low_known && high_known && lo > hi) { int swap = lo; lo = hi; hi = swap; }
    if (data->time_known) {
        (void)snprintf(clock, sizeof(clock), "%02u:%02u", data->hour, data->minute);
        (void)snprintf(date, sizeof(date), "%s %02u.%02u", weekdays[data->weekday], data->day, data->month);
    } else {
        (void)snprintf(clock, sizeof(clock), "--:--");
        (void)snprintf(date, sizeof(date), "-- --.--");
    }
    if (current_known) (void)snprintf(current, sizeof(current), "%+d", data->current);
    else (void)snprintf(current, sizeof(current), "--");
    if (low_known) (void)snprintf(low, sizeof(low), "%+d", lo);
    else (void)snprintf(low, sizeof(low), "--");
    if (high_known) (void)snprintf(high, sizeof(high), "%+d", hi);
    else (void)snprintf(high, sizeof(high), "--");
    int clock_end = 3 + text(&c, HOME_CLOCK, clock, 3, 1, true);
    int temp_x = clock_end > 67 ? clock_end + 6 : 86;
    int icon_x = clock_end > 67 ? 124 : 68;
    (void)text(&c, HOME_SMALL, date, 3, 24, true);
    if (icon_known) {
        home_glyph_t icon;
        if (lookup(&c, HOME_WEATHER, data->weather, strlen(data->weather), &icon))
            draw_glyph(&c, HOME_WEATHER, &icon, icon_x, 3);
    }
    int current_width = text(&c, HOME_TEMPERATURE, current, temp_x, 2, true);
    if (current_known) (void)text(&c, HOME_SMALL, "°", temp_x + current_width + 1, 2, true);
    int low_width = text(&c, HOME_SMALL, low, 68, 23, true);
    int high_width = text(&c, HOME_SMALL, high, 0, 0, false);
    (void)text(&c, HOME_SMALL, high, 138 - high_width, 23, true);
    if (!low_known || !high_known) return c.ok;
    int left = 68 + low_width + 2, right = 138 - high_width - 3;
    if (left > right) return false;
    line(&c, left, 27, right, 27);
    if (!current_known) return c.ok;
    if (data->current < lo) {
        line(&c, left, 27, left + 2, 25); line(&c, left, 27, left + 2, 29);
    } else if (data->current > hi) {
        line(&c, right, 27, right - 2, 25); line(&c, right, 27, right - 2, 29);
    } else {
        int marker = (left + right) / 2;
        if (lo != hi) {
            int numerator = (data->current - lo) * (right - left), denominator = hi - lo;
            int quotient = numerator / denominator, remainder = numerator % denominator;
            if (remainder * 2 > denominator || (remainder * 2 == denominator && quotient % 2)) ++quotient;
            marker = left + quotient;
        }
        for (int y = 26; y <= 28; ++y) for (int x = marker - 1; x <= marker + 1; ++x) pixel(&c, x, y);
    }
    return c.ok;
}
