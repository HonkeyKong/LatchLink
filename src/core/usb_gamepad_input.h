// Turns USB gamepad reports into normalized input. Platform independent; the
// TinyUSB callbacks in firmware/usb_host.c forward to it.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hid_gamepad_layout.h"
#include "input_pad.h"

typedef struct {
    bool owned;
    uint8_t dev_addr;
    uint8_t instance;
    hid_gamepad_layout_t layout;
    uint16_t stick;   // directions the stick is pressing
    uint32_t buttons; // held USB buttons, button 1 is bit 0
} usb_gamepad_input_t;

// The first gamepad mounted owns the input until it is removed. `layout` is NULL for
// one that isn't HID, whose reports go to usb_gamepad_input_sample().
bool usb_gamepad_input_mount(usb_gamepad_input_t *usb, uint8_t dev_addr, uint8_t instance,
                             const hid_gamepad_layout_t *layout);
// These return false if the device isn't the owner. Unmounting releases everything.
bool usb_gamepad_input_unmount(usb_gamepad_input_t *usb, input_pad_t *pad,
                               uint8_t dev_addr, uint8_t instance);
bool usb_gamepad_input_report(usb_gamepad_input_t *usb, const input_pad_map_t *map,
                              input_pad_t *pad, uint8_t dev_addr, uint8_t instance,
                              const uint8_t *data, uint16_t len);
bool usb_gamepad_input_sample(usb_gamepad_input_t *usb, const input_pad_map_t *map,
                              input_pad_t *pad, uint8_t dev_addr, uint8_t instance,
                              const hid_gamepad_sample_t *sample);
