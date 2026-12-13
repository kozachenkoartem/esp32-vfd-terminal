cmake_minimum_required(VERSION 3.16)
project(home_screen_tests LANGUAGES C CXX)
if(NOT HANDOFF_DIR OR NOT EXISTS "${HANDOFF_DIR}/assets/home_fonts.h")
    message(FATAL_ERROR "Set HANDOFF_DIR to the screen handoff directory")
endif()
enable_testing()
add_executable(home_screen_tests test.c ../../components/home_screen/home_screen.c
               ../../components/home_screen/home_screen_fonts.c)
target_include_directories(home_screen_tests PRIVATE ../../components/home_screen/include "${HANDOFF_DIR}/assets")
target_compile_options(home_screen_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_compile_definitions(home_screen_tests PRIVATE VECTOR_DIR="${HANDOFF_DIR}/vectors")
add_test(NAME home_screen_tests COMMAND home_screen_tests)
add_executable(weather_screen_tests test_weather.cpp ../../components/home_screen/home_screen.c
               ../../components/home_screen/home_screen_fonts.c
               ../../components/weather_state/weather_state.cpp ../../components/weather_screen/weather_screen.cpp)
target_include_directories(weather_screen_tests PRIVATE ../../components/home_screen/include
    ../../components/weather_state/include ../../components/weather_screen/include "${HANDOFF_DIR}/assets")
target_compile_features(weather_screen_tests PRIVATE cxx_std_17)
target_compile_options(weather_screen_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_compile_definitions(weather_screen_tests PRIVATE VECTOR_DIR="${HANDOFF_DIR}/vectors")
add_test(NAME weather_screen_tests COMMAND weather_screen_tests)
