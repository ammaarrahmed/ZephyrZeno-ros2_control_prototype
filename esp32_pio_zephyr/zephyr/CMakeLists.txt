cmake_minimum_required(VERSION 3.20.0)

# west builds do not use PlatformIO's board_build.cmake_extra_args, so put the
# zenoh-pico memory tuning here where the actual ESP32 Zephyr build will see it.
set(BATCH_UNICAST_SIZE 512 CACHE STRING "Zenoh unicast batch size for ESP32" FORCE)
set(BATCH_MULTICAST_SIZE 512 CACHE STRING "Zenoh multicast batch size for ESP32" FORCE)
set(FRAG_MAX_SIZE 1024 CACHE STRING "Zenoh fragment max size for ESP32" FORCE)

set(APP_ZENOH_MODULE_DIR "${CMAKE_CURRENT_LIST_DIR}/../modules/lib/zenoh-pico" CACHE PATH "Path to zenoh-pico Zephyr module")
if(NOT EXISTS "${APP_ZENOH_MODULE_DIR}/zephyr/module.yml")
	message(FATAL_ERROR "zenoh-pico Zephyr module not found at ${APP_ZENOH_MODULE_DIR}. Clone zenoh-pico 1.8.0 into modules/lib/zenoh-pico or pass -DAPP_ZENOH_MODULE_DIR=/path/to/zenoh-pico.")
endif()

list(APPEND ZEPHYR_EXTRA_MODULES "${APP_ZENOH_MODULE_DIR}")

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(zephyr_zenoh_joint_echo)

target_include_directories(app PRIVATE ../include)
target_sources(app PRIVATE ../src/main.c)