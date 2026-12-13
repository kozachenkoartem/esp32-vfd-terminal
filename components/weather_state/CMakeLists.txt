idf_component_register(SRCS "weather_state.cpp" "weather_json.cpp" "weather_text.cpp" "weather_fragments.cpp" "weather_session.cpp"
                       INCLUDE_DIRS "include" REQUIRES json)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
