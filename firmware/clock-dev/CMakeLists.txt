cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED HOME_SCREEN_ASSET_DIR OR NOT EXISTS "${HOME_SCREEN_ASSET_DIR}/home_fonts.h")
    message(FATAL_ERROR "Set HOME_SCREEN_ASSET_DIR to the approved handoff assets directory")
endif()
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../components"
    "${CMAKE_CURRENT_LIST_DIR}/../../shared/esp-device-components/components")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(vfd_clock_dev)
