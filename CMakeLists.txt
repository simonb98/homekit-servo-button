# HomeKit Servo Button - Press physical buttons via HomeKit
cmake_minimum_required(VERSION 3.10)

# Point to the esp-homekit-sdk components
set(EXTRA_COMPONENT_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/../esp-homekit-sdk/components
    ${CMAKE_CURRENT_LIST_DIR}/../esp-homekit-sdk/components/homekit
    ${CMAKE_CURRENT_LIST_DIR}/../esp-homekit-sdk/examples/common
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(homekit_servo_button)

