cmake_minimum_required(VERSION 3.16)
project(weather_mqtt_tests LANGUAGES C CXX)
if(NOT ESP_IDF_SOURCE_PATH OR NOT EXISTS "${ESP_IDF_SOURCE_PATH}/components/json/cJSON/cJSON.c")
    message(FATAL_ERROR "Set ESP_IDF_SOURCE_PATH to the ESP-IDF source directory")
endif()
enable_testing()
add_library(cjson "${ESP_IDF_SOURCE_PATH}/components/json/cJSON/cJSON.c")
target_include_directories(cjson PUBLIC "${ESP_IDF_SOURCE_PATH}/components/json/cJSON")
add_executable(weather_mqtt_tests test.cpp ../../components/weather_mqtt/weather_mqtt_queue.cpp)
target_include_directories(weather_mqtt_tests PRIVATE ../../components/weather_mqtt/include)
target_compile_features(weather_mqtt_tests PRIVATE cxx_std_17)
target_compile_options(weather_mqtt_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME weather_mqtt_tests COMMAND weather_mqtt_tests)
add_executable(weather_bridge_tests test_bridge.cpp ../../components/weather_mqtt/weather_mqtt_queue.cpp
    ../../components/weather_mqtt/weather_mqtt_bridge.cpp ../../components/weather_config/weather_config.cpp
    ../../components/weather_state/weather_state.cpp ../../components/weather_state/weather_text.cpp
    ../../components/weather_state/weather_json.cpp ../../components/weather_state/weather_fragments.cpp
    ../../components/weather_state/weather_session.cpp)
target_include_directories(weather_bridge_tests PRIVATE ../../components/weather_mqtt/include
    ../../components/weather_state/include ../../components/weather_config/include)
target_compile_features(weather_bridge_tests PRIVATE cxx_std_17)
target_compile_options(weather_bridge_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_link_libraries(weather_bridge_tests PRIVATE cjson)
add_test(NAME weather_bridge_tests COMMAND weather_bridge_tests)
add_executable(weather_esp_events_tests test_esp.cpp ../../components/weather_mqtt/weather_mqtt_queue.cpp
    ../../components/weather_mqtt/weather_mqtt_bridge.cpp ../../components/weather_mqtt/weather_mqtt_esp.cpp
    ../../shared/esp-device-components/components/device_mqtt/src/esp_mqtt_port.cpp
    ../../components/weather_config/weather_config.cpp ../../components/weather_state/weather_state.cpp
    ../../components/weather_state/weather_text.cpp ../../components/weather_state/weather_json.cpp
    ../../components/weather_state/weather_fragments.cpp ../../components/weather_state/weather_session.cpp)
target_include_directories(weather_esp_events_tests PRIVATE ../../components/weather_mqtt/include
    ../../components/weather_state/include ../../components/weather_config/include
    ../../shared/esp-device-components/components/device_mqtt/include
    ../../shared/esp-device-components/components/device_mqtt/tests/fake_esp)
target_compile_features(weather_esp_events_tests PRIVATE cxx_std_17)
target_compile_options(weather_esp_events_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_link_libraries(weather_esp_events_tests PRIVATE cjson)
add_test(NAME weather_esp_events_tests COMMAND weather_esp_events_tests)
add_executable(weather_client_id_tests test_client_id.cpp)
target_include_directories(weather_client_id_tests PRIVATE ../../firmware/clock-dev/main)
target_compile_features(weather_client_id_tests PRIVATE cxx_std_17)
target_compile_options(weather_client_id_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME weather_client_id_tests COMMAND weather_client_id_tests)
