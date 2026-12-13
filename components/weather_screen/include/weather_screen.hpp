#pragma once

#include "home_screen.h"
#include "weather_state.hpp"

namespace weather {
// Экран принимает значения только из уже проверенного локального представления.
bool render_screen(uint8_t* frame, size_t size, const home_fonts_t& fonts,
                   home_data_t clock, const View& view);
}
