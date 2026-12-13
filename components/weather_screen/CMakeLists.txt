idf_component_register(SRCS "weather_screen.cpp" INCLUDE_DIRS "include"
                       REQUIRES home_screen weather_state)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
