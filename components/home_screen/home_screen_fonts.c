#include "home_screen_fonts.h"
#include "home_fonts.h"

#include <string.h>

static bool find_glyph(void *context, home_font_id_t id, const char *key, size_t length,
                       home_glyph_t *result)
{
    (void)context;
    static const HdsFont *const fonts[] = {&hds_clock, &hds_temperature, &hds_small, &hds_weather};
    if ((unsigned)id >= sizeof(fonts) / sizeof(fonts[0])) return false;
    const HdsFont *font = fonts[id];
    for (unsigned i = 0; i < font->count; ++i) {
        const HdsGlyph *glyph = &font->glyphs[i];
        if (strlen((const char *)glyph->key) == length && memcmp(glyph->key, key, length) == 0) {
            *result = (home_glyph_t){font->bitmap + glyph->offset, glyph->width, glyph->height,
                                     glyph->advance, glyph->baseline};
            return true;
        }
    }
    return false;
}

home_fonts_t home_screen_fonts(void)
{
    return (home_fonts_t){
        .glyph = find_glyph,
        .spacing = {hds_clock.spacing, hds_temperature.spacing, hds_small.spacing, hds_weather.spacing},
        .baseline = {hds_clock.baseline, hds_temperature.baseline, hds_small.baseline, hds_weather.baseline},
    };
}
