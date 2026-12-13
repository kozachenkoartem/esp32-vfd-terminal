#include "home_screen.h"
#include "home_screen_fonts.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool pixel_at(const uint8_t *frame, unsigned x, unsigned y)
{
    const unsigned bit = y * HOME_WIDTH + x;
    return (frame[bit / 8] & (0x80u >> (bit % 8))) != 0;
}

int main(void)
{
    const home_fonts_t fonts_value = home_screen_fonts();
    const home_fonts_t *fonts = &fonts_value;
    const struct { const char *name; home_data_t data; } vectors[] = {
        {"normal", {8,45,10,12,3,5,-2,8,"sun",true,true,false,false,false,false,false,false}},
        {"below_range", {23,59,14,12,0,-15,-5,10,"cloud",true,true,false,false,false,false,false,false}},
        {"above_range", {6,30,15,12,1,27,-5,10,"rain",true,true,false,false,false,false,false,false}},
        {"extreme_negative", {0,0,16,12,2,-99,-99,99,"sun",true,true,false,false,false,false,false,false}},
        {"extreme_positive", {11,11,17,12,3,99,-99,99,"sun",true,true,false,false,false,false,false,false}},
        {"equal_range", {12,34,18,12,4,0,0,0,"sun",true,true,false,false,false,false,false,false}},
        {"rounding_tie", {20,20,19,12,5,2,0,4,"sun",true,true,false,false,false,false,false,false}},
        {"swapped_range", {16,20,20,12,6,3,12,-5,"cloud",true,true,false,false,false,false,false,false}},
    };
    uint8_t frame[HOME_FRAME_BYTES], expected[HOME_FRAME_BYTES];
    memset(frame, 0xff, sizeof(frame));
    for (size_t i = 0; i < sizeof(vectors) / sizeof(vectors[0]); ++i) {
        char path[512];
        assert(snprintf(path, sizeof(path), "%s/%s.bin", VECTOR_DIR, vectors[i].name) > 0);
        FILE *file = fopen(path, "rb");
        assert(file != NULL);
        assert(fread(expected, 1, sizeof(expected), file) == sizeof(expected));
        assert(fgetc(file) == EOF);
        assert(fclose(file) == 0);
        assert(home_screen_render(frame, sizeof(frame), fonts, &vectors[i].data));
        if (memcmp(frame, expected, sizeof(frame)) != 0) {
            fprintf(stderr, "Вектор не совпал: %s\n", vectors[i].name);
            return 1;
        }
    }
    home_data_t invalid = vectors[0].data;
    invalid.current = 100;
    assert(!home_screen_render(frame, sizeof(frame), fonts, &invalid));
    invalid = vectors[0].data;
    invalid.weather = "unknown";
    assert(!home_screen_render(frame, sizeof(frame), fonts, &invalid));
    home_data_t sample = vectors[0].data;
    for (unsigned weekday = 0; weekday < 7; ++weekday) {
        sample.weekday = weekday;
        for (unsigned minute = 0; minute < 24 * 60; ++minute) {
            sample.hour = minute / 60;
            sample.minute = minute % 60;
            assert(home_screen_render(frame, sizeof(frame), fonts, &sample));
        }
    }
    sample = vectors[0].data;
    assert(home_screen_render(expected, sizeof(expected), fonts, &sample));
    sample.hide_colon = true;
    assert(home_screen_render(frame, sizeof(frame), fonts, &sample));
    unsigned changed = 0;
    for (unsigned y = 0; y < HOME_HEIGHT; ++y) {
        for (unsigned x = 0; x < HOME_WIDTH; ++x) {
            unsigned bit = y * HOME_WIDTH + x;
            uint8_t mask = (uint8_t)(0x80u >> (bit % 8));
            if ((frame[bit / 8] ^ expected[bit / 8]) & mask) {
                assert(x >= 31 && x < 35 && y >= 1 && y < 21);
                assert((frame[bit / 8] & mask) == 0);
                ++changed;
            }
        }
    }
    assert(changed > 0);
    sample.hide_colon = false;
    for (int current = -99; current <= 99; ++current) {
        sample.current = current;
        assert(home_screen_render(frame, sizeof(frame), fonts, &sample));
    }
    sample.time_known = false;
    sample.weather_known = false;
    sample.weather = NULL;
    assert(home_screen_render(frame, sizeof(frame), fonts, &sample));
    memcpy(expected, frame, sizeof(expected));
    sample.hide_colon = true;
    assert(home_screen_render(frame, sizeof(frame), fonts, &sample));
    assert(memcmp(frame, expected, sizeof(frame)) == 0);
    for (unsigned y = 3; y < 17; ++y) {
        for (unsigned x = 68; x < 82; ++x) {
            unsigned bit = y * HOME_WIDTH + x;
            assert((frame[bit / 8] & (0x80u >> (bit % 8))) == 0);
        }
    }
    for (unsigned x = 90; x < 115; ++x) {
        unsigned bit = 27 * HOME_WIDTH + x;
        assert((frame[bit / 8] & (0x80u >> (bit % 8))) == 0);
    }
    sample.time_known = true;
    assert(home_screen_render(frame, sizeof(frame), fonts, &sample));

    sample = vectors[0].data;
    sample.independent_weather = true;
    sample.icon_known = true;
    sample.low_known = true;
    sample.high_known = true;
    sample.current_known = false;
    assert(home_screen_render(frame, sizeof(frame), fonts, &sample));
    assert(pixel_at(frame, 100, 27));
    for (unsigned x = 90; x < 115; ++x) assert(!pixel_at(frame, x, 26));
    sample.current_known = true;
    sample.high_known = false;
    assert(home_screen_render(frame, sizeof(frame), fonts, &sample));
    for (unsigned x = 90; x < 115; ++x) assert(!pixel_at(frame, x, 27));
    sample.icon_known = false;
    sample.weather = NULL;
    assert(home_screen_render(frame, sizeof(frame), fonts, &sample));
    for (unsigned y = 3; y < 17; ++y)
        for (unsigned x = 68; x < 82; ++x) assert(!pixel_at(frame, x, y));
    return 0;
}
