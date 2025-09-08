#
# Copyright (c) 2024 Nordic Semiconductor
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

cmake_minimum_required(VERSION 3.20.0)

find_package(git QUIET)


execute_process( COMMAND git apply --check ${CMAKE_SOURCE_DIR}/ncs_patch.patch
                 WORKING_DIRECTORY $ENV{ZEPHYR_BASE}/../nrf
                 RESULT_VARIABLE NCS_PATCH_CHECK_RESULT
                 OUTPUT_QUIET ERROR_QUIET
)
if(NCS_PATCH_CHECK_RESULT EQUAL 0)
    execute_process( COMMAND git apply ${CMAKE_SOURCE_DIR}/ncs_patch.patch
                     WORKING_DIRECTORY $ENV{ZEPHYR_BASE}/../nrf
    )
    message(STATUS "Applied ncs_patch.patch")
else()
    message(STATUS "ncs_patch.patch already applied or conflicts exist")
endif()

# Apply zephyr_patch.patch only if not already applied
execute_process( COMMAND git apply --check ${CMAKE_SOURCE_DIR}/zephyr_patch.patch
                 WORKING_DIRECTORY $ENV{ZEPHYR_BASE}
                 RESULT_VARIABLE ZEPHYR_PATCH_CHECK_RESULT
                 OUTPUT_QUIET ERROR_QUIET
)
if(ZEPHYR_PATCH_CHECK_RESULT EQUAL 0)
    execute_process( COMMAND git apply ${CMAKE_SOURCE_DIR}/zephyr_patch.patch
                     WORKING_DIRECTORY $ENV{ZEPHYR_BASE}
    )
    message(STATUS "Applied zephyr_patch.patch")
else()
    message(STATUS "zephyr_patch.patch already applied or conflicts exist")
endif()



find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(hello_world)

target_sources(app PRIVATE 
    src/main.c
    src/app_threads.c
    
    src/demo_adv.c
    src/demo_conn.c
    src/demo_processing.c
    src/demo_sleep_modes.c

    src/app_nsms.c

    src/interfaces/app_buttons.c
    src/interfaces/app_leds.c
    src/interfaces/app_uart_console.c
)

target_include_directories(app PRIVATE 
	include
)
