cmake_minimum_required(VERSION 3.16)
project(weather_state_tests LANGUAGES CXX)
enable_testing()
add_executable(weather_state_tests test.cpp ../../components/weather_state/weather_state.cpp
               ../../components/weather_state/weather_fragments.cpp)
target_include_directories(weather_state_tests PRIVATE ../../components/weather_state/include)
target_compile_features(weather_state_tests PRIVATE cxx_std_17)
target_compile_options(weather_state_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME weather_state_tests COMMAND weather_state_tests)
