cmake_minimum_required(VERSION 3.16)
project(weather_config_tests LANGUAGES CXX)
enable_testing()
add_executable(weather_config_tests test.cpp ../../components/weather_config/weather_config.cpp
               ../../components/weather_config/weather_config_storage.cpp ../../components/weather_config/weather_device_settings.cpp
               ../../components/weather_state/weather_state.cpp ../../components/weather_state/weather_text.cpp)
target_include_directories(weather_config_tests PRIVATE ../../components/weather_config/include ../../components/weather_state/include
    ../../shared/esp-device-components/components/device_storage/include)
target_compile_features(weather_config_tests PRIVATE cxx_std_17)
target_compile_options(weather_config_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME weather_config_tests COMMAND weather_config_tests)
