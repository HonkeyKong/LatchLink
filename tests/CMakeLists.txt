# Host-side tests for the platform-independent code. Needs no Pico SDK.
cmake_minimum_required(VERSION 3.13)
project(latchlink_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

enable_testing()

set(CORE_DIR ${CMAKE_CURRENT_LIST_DIR}/../src/core)

add_library(latchlink_core STATIC
    ${CORE_DIR}/dhcp_server.c
    ${CORE_DIR}/hid_descriptor.c
    ${CORE_DIR}/hid_gamepad_layout.c
    ${CORE_DIR}/hid_mouse_layout.c
    ${CORE_DIR}/input_pad.c
    ${CORE_DIR}/input_state.c
    ${CORE_DIR}/output_select.c
    ${CORE_DIR}/settings.c
    ${CORE_DIR}/snes_mouse_port.c
    ${CORE_DIR}/snes_mouse_report.c
    ${CORE_DIR}/usb_gamepad_input.c
    ${CORE_DIR}/usb_mouse_input.c
    ${CORE_DIR}/vaus_port.c
    ${CORE_DIR}/xinput_report.c
)
target_include_directories(latchlink_core PUBLIC ${CORE_DIR})
target_compile_options(latchlink_core PUBLIC
    -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all)
target_link_options(latchlink_core PUBLIC -fsanitize=address,undefined)

foreach(test_name test_snes_mouse_report test_input_state test_snes_mouse_port test_usb_mouse_input
                  test_settings test_dhcp_server test_hid_mouse_layout test_vaus_port
                  test_hid_gamepad_layout test_usb_gamepad_input test_pad_port test_output_select
                  test_xinput_report)
    add_executable(${test_name} ${test_name}.c)
    target_link_libraries(${test_name} PRIVATE latchlink_core)
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
