// Finds the buttons and motion axes in a USB HID mouse's reports from its
// report descriptor. Platform independent.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hid_descriptor.h"

typedef struct {
    uint8_t report_id; // the report's first byte, 0 = reports have no ID
    hid_field_t left;
    hid_field_t right;
    hid_field_t x;
    hid_field_t y;
} hid_mouse_layout_t;

typedef struct {
    bool left;
    bool right;
    int32_t dx;
    int32_t dy;
} hid_mouse_sample_t;

// Returns false if the descriptor has no relative mouse or is malformed.
bool hid_mouse_layout_parse(const uint8_t *desc, uint16_t len, hid_mouse_layout_t *out);

// Returns false for other report IDs and for reports too short to hold every field.
bool hid_mouse_layout_decode(const hid_mouse_layout_t *layout, const uint8_t *report, uint16_t len,
                             hid_mouse_sample_t *out);
