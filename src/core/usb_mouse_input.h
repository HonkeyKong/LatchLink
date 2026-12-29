// Turns USB HID mouse reports into normalized input. Platform independent; the
// TinyUSB callbacks in firmware/usb_host.c forward to it.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hid_mouse_layout.h"
#include "input_state.h"

typedef struct {
    bool owned;
    uint8_t dev_addr;
    uint8_t instance;
    hid_mouse_layout_t layout;
} usb_mouse_input_t;

// The first mouse mounted owns the input until it is removed. Competing devices
// are ignored rather than merged, which would risk stuck or dropped buttons.
bool usb_mouse_input_mount(usb_mouse_input_t *usb, uint8_t dev_addr, uint8_t instance,
                           const hid_mouse_layout_t *layout);

// `mouse` is shared with the console side; the caller must hold its lock.
void usb_mouse_input_unmount(usb_mouse_input_t *usb, input_mouse_t *mouse,
                             uint8_t dev_addr, uint8_t instance);
void usb_mouse_input_report(const usb_mouse_input_t *usb, input_mouse_t *mouse,
                            uint8_t dev_addr, uint8_t instance,
                            const uint8_t *data, uint16_t len);
