cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(e73_hub_project)

target_include_directories(app PRIVATE include)

target_sources(app PRIVATE 
    src/main.c
    src/io_control.c
    src/mp2731.c
    src/uart_comm.c
    src/usb_comm.c
    src/ble_comm.c
)
