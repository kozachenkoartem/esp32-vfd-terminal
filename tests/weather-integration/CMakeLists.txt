cmake_minimum_required(VERSION 3.16)
project(weather_integration_tests LANGUAGES C CXX)
if(NOT HANDOFF_DIR OR NOT EXISTS "${HANDOFF_DIR}/assets/home_fonts.h")
    message(FATAL_ERROR "Set HANDOFF_DIR to the screen handoff directory")
endif()
if(NOT ESP_IDF_SOURCE_PATH OR NOT EXISTS "${ESP_IDF_SOURCE_PATH}/components/json/cJSON/cJSON.c")
    message(FATAL_ERROR "Set ESP_IDF_SOURCE_PATH to the ESP-IDF source directory")
endif()
enable_testing()
add_library(cjson "${ESP_IDF_SOURCE_PATH}/components/json/cJSON/cJSON.c")
target_include_directories(cjson PUBLIC "${ESP_IDF_SOURCE_PATH}/components/json/cJSON")
add_executable(weather_integration_tests test.cpp
    ../../components/home_screen/home_screen.c ../../components/home_screen/home_screen_fonts.c
    ../../components/weather_state/weather_state.cpp ../../components/weather_state/weather_json.cpp ../../components/weather_state/weather_text.cpp
    ../../components/weather_state/weather_fragments.cpp ../../components/weather_state/weather_session.cpp
    ../../components/weather_screen/weather_screen.cpp)
target_include_directories(weather_integration_tests PRIVATE ../../components/home_screen/include
    ../../components/weather_state/include ../../components/weather_screen/include "${HANDOFF_DIR}/assets")
target_compile_features(weather_integration_tests PRIVATE cxx_std_17)
target_compile_options(weather_integration_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_compile_definitions(weather_integration_tests PRIVATE VECTOR_DIR="${HANDOFF_DIR}/vectors")
target_link_libraries(weather_integration_tests PRIVATE cjson)
add_test(NAME weather_integration_tests COMMAND weather_integration_tests)
