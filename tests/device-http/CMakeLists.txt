cmake_minimum_required(VERSION 3.16)
project(device_http_tests LANGUAGES C CXX)
if(NOT ESP_IDF_SOURCE_PATH OR NOT EXISTS "${ESP_IDF_SOURCE_PATH}/components/json/cJSON/cJSON.c")
    message(FATAL_ERROR "Set ESP_IDF_SOURCE_PATH to the ESP-IDF source directory")
endif()
enable_testing()
add_library(cjson "${ESP_IDF_SOURCE_PATH}/components/json/cJSON/cJSON.c")
target_include_directories(cjson PUBLIC "${ESP_IDF_SOURCE_PATH}/components/json/cJSON")
add_executable(device_http_tests test.cpp ../../firmware/clock-dev/main/device_http.cpp
    ../../components/weather_config/weather_config.cpp ../../components/weather_config/weather_config_storage.cpp
    ../../components/weather_config/weather_device_settings.cpp ../../components/weather_state/weather_state.cpp
    ../../components/weather_state/weather_text.cpp ../../shared/esp-device-components/components/device_web/src/json.cpp)
target_include_directories(device_http_tests PRIVATE fake ../../firmware/clock-dev/main
    ../../components/weather_config/include ../../components/weather_state/include
    ../../shared/esp-device-components/components/device_storage/include
    ../../shared/esp-device-components/components/device_web/include)
target_compile_features(device_http_tests PRIVATE cxx_std_17)
target_compile_options(device_http_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_link_libraries(device_http_tests PRIVATE cjson)
add_test(NAME device_http_tests COMMAND device_http_tests)
