// Walks a USB HID report descriptor and reads fields out of reports (Device Class
// Definition for HID 1.11, section 6.2.2). Platform independent.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t bit; // from the start of the report, including any report ID byte
    uint8_t size; // in bits, 0 = absent
} hid_field_t;

// One variable, non-constant input field. Usages have the usage page in the high
// half and the usage ID in the low half.
typedef struct {
    uint32_t application; // of the enclosing top-level collection, 0 = none
    uint32_t usage;       // 0 = none
    uint8_t report_id;    // 0 = reports have no ID
    hid_field_t position;
    bool relative;
    int32_t logical_min;
    int32_t logical_max;
} hid_input_t;

typedef void (*hid_input_handler_t)(void *context, const hid_input_t *input);

// Calls `handler` for every input field of up to 16 bits, in descriptor order.
// Returns false if the descriptor is malformed, possibly after some calls.
bool hid_descriptor_walk(const uint8_t *desc, uint16_t len, hid_input_handler_t handler,
                         void *context);

// `len` is the report's length in bytes. An absent field always fits.
bool hid_field_fits(hid_field_t field, uint16_t len);
// The field must fit. An absent field reads as 0.
uint32_t hid_field_unsigned(const uint8_t *report, hid_field_t field);
int32_t hid_field_signed(const uint8_t *report, hid_field_t field);
