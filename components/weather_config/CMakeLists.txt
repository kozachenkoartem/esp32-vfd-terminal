idf_component_register(SRCS "weather_config.cpp" "weather_config_storage.cpp" "weather_device_settings.cpp"
                       INCLUDE_DIRS "include" REQUIRES weather_state device_storage)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
