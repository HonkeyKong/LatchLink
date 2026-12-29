// Finds the buttons, D-pad and left stick in a USB HID gamepad's or joystick's
// reports from its report descriptor. Platform independent.
//
// Xbox controllers aren't HID devices, see xinput_report.h.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hid_descriptor.h"

#define HID_GAMEPAD_BUTTONS 32
#define HID_GAMEPAD_AXIS_ONE 256

typedef struct {
    hid_field_t field;
    int32_t min;
    int32_t max;
} hid_gamepad_axis_t;

typedef struct {
    uint8_t report_id; // the report's first byte, 0 = reports have no ID
    hid_field_t buttons[HID_GAMEPAD_BUTTONS];
    hid_field_t dpad[4]; // up, down, right, left, as separate buttons
    hid_gamepad_axis_t hat;
    hid_gamepad_axis_t x;
    hid_gamepad_axis_t y;
} hid_gamepad_layout_t;

typedef struct {
    uint32_t buttons;    // button 1 is bit 0
    uint16_t directions; // PAD_UP to PAD_RIGHT, from the hat or D-pad buttons
    int32_t x;           // the stick, full travel is +/-HID_GAMEPAD_AXIS_ONE
    int32_t y;           // positive = down
} hid_gamepad_sample_t;

// Returns false if the descriptor is malformed or has no gamepad with a button and
// a way to give directions.
bool hid_gamepad_layout_parse(const uint8_t *desc, uint16_t len, hid_gamepad_layout_t *out);

// Returns false for other report IDs and for reports too short to hold every field.
bool hid_gamepad_layout_decode(const hid_gamepad_layout_t *layout, const uint8_t *report,
                               uint16_t len, hid_gamepad_sample_t *out);
