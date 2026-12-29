// LatchLink: USB mouse input with SNES mouse or Vaus paddle output, and USB gamepad
// input with NES or SNES controller output.
//
// Core 0 runs the USB host and writes the input state. Core 1 owns the console
// port. Diagnostics go to the default UART because native USB is the host port.
// On a Pico W, core 0 also runs the configuration web server. Other boards run
// it instead of the USB host when powered on from a computer.
#include <stdio.h>

#include "hardware/clocks.h"
#include "pico/critical_section.h"
#include "pico/stdlib.h"
#include "tusb.h"

#include "console_output.h"
#include "input_pad.h"
#include "input_state.h"
#include "output_protocol.h"
#include "usb_host.h"
#ifdef LATCHLINK_CONFIG_PAGE
#include "device_config.h"
#include "settings.h"
#include "web_server.h"
#endif
#ifdef LATCHLINK_USB_NETWORK
#include "usb_network.h"
#endif
#ifdef LATCHLINK_WIFI
#include "wifi.h"
#endif

#ifndef LATCHLINK_SCALE_Q8
#define LATCHLINK_SCALE_Q8 (INPUT_ONE / 4)
#endif
#ifndef LATCHLINK_MAX_PENDING
#define LATCHLINK_MAX_PENDING 127
#endif
#ifndef LATCHLINK_OUTPUT
#define LATCHLINK_OUTPUT OUTPUT_SNES_MOUSE
#endif
#ifndef LATCHLINK_PAD_OUTPUT
#define LATCHLINK_PAD_OUTPUT OUTPUT_NES_PAD
#endif

#define USB_HOST_RHPORT 0

static input_mouse_t mouse;
static input_pad_t pad;
static critical_section_t input_lock;

static void led_init(void) {
#ifdef PICO_DEFAULT_LED_PIN
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
    gpio_put(PICO_DEFAULT_LED_PIN, true);
#endif
}

int main(void) {
    // Native USB doesn't need this speed, but the serializer's polling latency and
    // the filter in console_clock.pio were developed at it.
    set_sys_clock_khz(168000, true);
    stdio_init_all();
    printf("LatchLink " LATCHLINK_VERSION " starting\n");

    input_mouse_config_t config = input_mouse_default_config();
    config.scale_q8 = LATCHLINK_SCALE_Q8;
    config.max_pending = LATCHLINK_MAX_PENDING;
    input_mouse_init(&mouse, &config);

    critical_section_init(&input_lock);
    usb_host_init(&mouse, &pad, &input_lock);
    console_output_start(&mouse, &pad, &input_lock, LATCHLINK_OUTPUT);

#ifdef LATCHLINK_CONFIG_PAGE
    settings_t defaults = settings_defaults(LATCHLINK_SCALE_Q8, LATCHLINK_MAX_PENDING);
    defaults.output = LATCHLINK_OUTPUT;
    defaults.pad_output = LATCHLINK_PAD_OUTPUT;
    device_config_init(&mouse, &input_lock, &defaults);
#else
    input_pad_map_t pad_map = input_pad_default_map();
    usb_host_configure(LATCHLINK_OUTPUT, LATCHLINK_PAD_OUTPUT, &pad_map);
#endif

#ifdef LATCHLINK_USB_NETWORK
    if (usb_network_init()) {
        web_server_init();
        led_init();
        while (true) {
            usb_network_poll();
        }
    }
#endif

#ifdef LATCHLINK_WIFI
    // The mouse and the console port work without the radio.
    if (wifi_init()) {
        web_server_init();
    }
#endif

    tuh_init(USB_HOST_RHPORT);
    led_init();

    while (true) {
        tuh_task();
#ifdef LATCHLINK_WIFI
        wifi_poll();
#endif
    }
}
