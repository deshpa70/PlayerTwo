cmake_minimum_required(VERSION 3.13)
set(PICO_BOARD pico2 CACHE STRING "Board type")   # RP2350 - change if Proton SDK ships its own board file
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(player_two_controller C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_executable(player_two_controller main.c)
target_include_directories(player_two_controller PRIVATE ../common)
target_link_libraries(player_two_controller pico_stdlib hardware_i2c hardware_uart)
pico_add_extra_outputs(player_two_controller)
