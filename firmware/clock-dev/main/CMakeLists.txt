set(VFD_MQTT_CA_PEM "")
if(DEFINED VFD_MQTT_CA_FILE AND NOT VFD_MQTT_CA_FILE STREQUAL "")
    if(NOT EXISTS "${VFD_MQTT_CA_FILE}")
        message(FATAL_ERROR "VFD_MQTT_CA_FILE does not exist")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${VFD_MQTT_CA_FILE}")
    file(READ "${VFD_MQTT_CA_FILE}" VFD_MQTT_CA_PEM)
endif()
configure_file("${CMAKE_CURRENT_LIST_DIR}/mqtt_ca.hpp.in" "${CMAKE_CURRENT_BINARY_DIR}/mqtt_ca.hpp" @ONLY)

set(VFD_DIAGNOSTIC_SOURCES "")
if(DEFINED VFD_DNS_PROBE_SOURCE AND NOT VFD_DNS_PROBE_SOURCE STREQUAL "")
    list(APPEND VFD_DIAGNOSTIC_SOURCES "${VFD_DNS_PROBE_SOURCE}")
endif()

idf_component_register(
    SRCS "main.cpp" "device_http.cpp" "weather_runtime.cpp"
         ${VFD_DIAGNOSTIC_SOURCES}
         "../../../shared/esp-device-components/examples/managed_device/main/mqtt_settings.cpp"
         "../../../shared/esp-device-components/examples/managed_device/main/portal_settings.cpp"
    INCLUDE_DIRS "." "${CMAKE_CURRENT_BINARY_DIR}" "../../../shared/esp-device-components/examples/managed_device/main"
    REQUIRES home_screen noritake_vfd weather_config weather_mqtt weather_screen weather_clock device_storage device_tls device_auth device_network
             device_ota device_web device_time device_mqtt esp_https_server esp_wifi)

if(VFD_DIAGNOSTIC_SOURCES)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE VFD_DNS_PROBE=1)
endif()
