cmake_minimum_required(VERSION 3.13)
set(PICO_BOARD pico2 CACHE STRING "Board type")
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(player_two_console C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_executable(player_two_console main.c hub75.c st7735.c sd_stats.c)
pico_generate_pio_header(player_two_console ${CMAKE_CURRENT_LIST_DIR}/hub75.pio)
target_include_directories(player_two_console PRIVATE ../common)
target_link_libraries(player_two_console
    pico_stdlib pico_multicore hardware_pio hardware_spi hardware_uart)
pico_add_extra_outputs(player_two_console)
