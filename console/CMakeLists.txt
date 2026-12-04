cmake_minimum_required(VERSION 3.13)
set(PICO_BOARD proton CACHE STRING "Board type")
list(APPEND PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/../common)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(player_two_console C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_library(hub75 INTERFACE)
target_sources(hub75 INTERFACE ${CMAKE_CURRENT_LIST_DIR}/hub75.c)
target_link_libraries(hub75 INTERFACE pico_stdlib pico_multicore hardware_pio)
pico_generate_pio_header(hub75 ${CMAKE_CURRENT_LIST_DIR}/hub75.pio)

add_executable(player_two_console main.c ili9341.c sd_stats.c)
target_include_directories(player_two_console PRIVATE ../common)
target_link_libraries(player_two_console
    hub75 hardware_spi hardware_uart)
pico_add_extra_outputs(player_two_console)

add_executable(matrix_scan EXCLUDE_FROM_ALL matrix_scan.c)
target_link_libraries(matrix_scan hub75)
pico_add_extra_outputs(matrix_scan)

add_executable(matrix_gpio_test EXCLUDE_FROM_ALL matrix_gpio_test.c)
target_link_libraries(matrix_gpio_test pico_stdlib)
pico_add_extra_outputs(matrix_gpio_test)

add_executable(matrix_gpio_test_gp3_abc EXCLUDE_FROM_ALL matrix_gpio_test.c)
target_compile_definitions(matrix_gpio_test_gp3_abc PRIVATE HUB75_G1=3 MATRIX_TEST_ADDRESS_BITS=3)
target_link_libraries(matrix_gpio_test_gp3_abc pico_stdlib)
pico_add_extra_outputs(matrix_gpio_test_gp3_abc)

add_executable(spi_bench EXCLUDE_FROM_ALL spi_bench.c ili9341.c)
target_link_libraries(spi_bench pico_stdlib hardware_spi)
pico_enable_stdio_usb(spi_bench 1)
pico_enable_stdio_uart(spi_bench 0)
pico_add_extra_outputs(spi_bench)
