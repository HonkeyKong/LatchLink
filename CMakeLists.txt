cmake_minimum_required(VERSION 3.13)

if(NOT PICO_SDK_PATH AND NOT DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH ${CMAKE_CURRENT_LIST_DIR}/.deps/pico-sdk)
elseif(NOT PICO_SDK_PATH)
    set(PICO_SDK_PATH $ENV{PICO_SDK_PATH})
endif()

set(PICO_BOARD pico CACHE STRING "Target board: pico or pico_w")
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

include(${PICO_SDK_PATH}/pico_sdk_init.cmake)

project(latchlink VERSION 0.1.0 LANGUAGES C CXX ASM)

pico_sdk_init()

set(LATCHLINK_SCALE_Q8 64 CACHE STRING "Motion scale, 256 = 1:1")
set(LATCHLINK_MAX_PENDING 127 CACHE STRING "Backlog limit per axis in counts")
set(LATCHLINK_OUTPUT snes_mouse CACHE STRING "What a mouse acts as: snes_mouse or vaus (experimental)")
set_property(CACHE LATCHLINK_OUTPUT PROPERTY STRINGS snes_mouse vaus)
if(LATCHLINK_OUTPUT STREQUAL "snes_mouse")
    set(output_protocol OUTPUT_SNES_MOUSE)
elseif(LATCHLINK_OUTPUT STREQUAL "vaus")
    set(output_protocol OUTPUT_VAUS)
else()
    message(FATAL_ERROR "LATCHLINK_OUTPUT must be snes_mouse or vaus, not '${LATCHLINK_OUTPUT}'")
endif()
set(LATCHLINK_PAD_OUTPUT nes_pad CACHE STRING "What a gamepad acts as: nes_pad or snes_pad")
set_property(CACHE LATCHLINK_PAD_OUTPUT PROPERTY STRINGS nes_pad snes_pad)
if(LATCHLINK_PAD_OUTPUT STREQUAL "nes_pad")
    set(pad_output_protocol OUTPUT_NES_PAD)
elseif(LATCHLINK_PAD_OUTPUT STREQUAL "snes_pad")
    set(pad_output_protocol OUTPUT_SNES_PAD)
else()
    message(FATAL_ERROR "LATCHLINK_PAD_OUTPUT must be nes_pad or snes_pad, not '${LATCHLINK_PAD_OUTPUT}'")
endif()
option(LATCHLINK_LOG_REPORTS "Print every raw HID report to the UART" OFF)

if(PICO_CYW43_SUPPORTED)
    option(LATCHLINK_WIFI "Wi-Fi configuration page" ON)
    set(LATCHLINK_AP_PASSWORD latchlink CACHE STRING "Setup network password, 8 to 63 characters")
endif()
option(LATCHLINK_USB_NETWORK "Without Wi-Fi: configuration page over USB when powered on from a computer" ON)
if(PICO_CYW43_SUPPORTED AND LATCHLINK_WIFI)
    set(config_network wifi)
elseif(LATCHLINK_USB_NETWORK)
    set(config_network usb)
else()
    set(config_network none)
endif()

add_executable(latchlink
    src/core/hid_descriptor.c
    src/core/hid_gamepad_layout.c
    src/core/hid_mouse_layout.c
    src/core/input_pad.c
    src/core/input_state.c
    src/core/output_select.c
    src/core/snes_mouse_port.c
    src/core/snes_mouse_report.c
    src/core/usb_gamepad_input.c
    src/core/usb_mouse_input.c
    src/core/vaus_port.c
    src/core/xinput_report.c
    src/firmware/console_output.c
    src/firmware/main.c
    src/firmware/usb_host.c
    src/firmware/xinput_host.c
)

target_include_directories(latchlink PRIVATE src/core src/firmware)

pico_generate_pio_header(latchlink ${CMAKE_CURRENT_LIST_DIR}/src/firmware/console_clock.pio)

pico_set_program_version(latchlink ${PROJECT_VERSION})
target_compile_definitions(latchlink PRIVATE
    LATCHLINK_VERSION="${PROJECT_VERSION}"
    LATCHLINK_SCALE_Q8=${LATCHLINK_SCALE_Q8}
    LATCHLINK_MAX_PENDING=${LATCHLINK_MAX_PENDING}
    LATCHLINK_OUTPUT=${output_protocol}
    LATCHLINK_PAD_OUTPUT=${pad_output_protocol}
    $<$<BOOL:${LATCHLINK_LOG_REPORTS}>:LATCHLINK_LOG_REPORTS>
)

target_compile_options(latchlink PRIVATE -Wall -Wextra)

target_link_libraries(latchlink PRIVATE
    hardware_pio
    pico_multicore
    pico_stdlib
    pico_sync
    tinyusb_host
)

if(config_network STREQUAL "wifi")
    if(NOT TARGET pico_cyw43_arch_lwip_poll)
        message(FATAL_ERROR "Wi-Fi needs the SDK's cyw43-driver and lwip submodules, see README.md")
    endif()
    target_sources(latchlink PRIVATE src/firmware/wifi.c)
    target_compile_definitions(latchlink PRIVATE
        LATCHLINK_WIFI
        LATCHLINK_AP_PASSWORD="${LATCHLINK_AP_PASSWORD}"
    )
    target_link_libraries(latchlink PRIVATE
        hardware_watchdog
        pico_cyw43_arch_lwip_poll
    )
elseif(config_network STREQUAL "usb")
    if(NOT TARGET pico_lwip_http)
        message(FATAL_ERROR "The USB network needs the SDK's lwip submodule, see README.md. "
                            "To build without it, set LATCHLINK_USB_NETWORK=OFF.")
    endif()
    target_sources(latchlink PRIVATE
        src/firmware/usb_descriptors.c
        src/firmware/usb_network.c
    )
    target_compile_definitions(latchlink PRIVATE LATCHLINK_USB_NETWORK)
    target_link_libraries(latchlink PRIVATE
        pico_lwip
        pico_lwip_arch
        pico_unique_id
        tinyusb_device
    )
endif()

if(NOT config_network STREQUAL "none")
    target_sources(latchlink PRIVATE
        src/core/dhcp_server.c
        src/core/settings.c
        src/firmware/device_config.c
        src/firmware/net_services.c
        src/firmware/web_server.c
    )
    target_compile_definitions(latchlink PRIVATE
        LATCHLINK_CONFIG_PAGE
        # Settings are saved while core 1 runs, see src/core/console_ram.h.
        PICO_FLASH_ASSUME_CORE1_SAFE=1
    )
    target_link_libraries(latchlink PRIVATE
        hardware_flash
        pico_flash
        pico_lwip_http
        pico_lwip_mdns
    )
    pico_set_lwip_httpd_content(latchlink PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/web/index.html
        ${CMAKE_CURRENT_LIST_DIR}/web/404.html
    )

    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_custom_command(TARGET latchlink POST_BUILD
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/tools/check_core1_ram.py
            ${CMAKE_OBJDUMP} $<TARGET_FILE:latchlink>
        VERBATIM)
endif()

# Native USB is the host port, so diagnostics use the UART.
pico_enable_stdio_uart(latchlink 1)
pico_enable_stdio_usb(latchlink 0)

target_link_options(latchlink PRIVATE -Xlinker --print-memory-usage)

pico_add_extra_outputs(latchlink)
