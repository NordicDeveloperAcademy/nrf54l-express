#
# Copyright (c) 2024 Nordic Semiconductor
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

cmake_minimum_required(VERSION 3.20.0)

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
