idf_component_register(SRCS "weather_mqtt_queue.cpp" "weather_mqtt_bridge.cpp" "weather_mqtt_esp.cpp"
                       INCLUDE_DIRS "include" REQUIRES weather_state weather_config device_mqtt mqtt)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
