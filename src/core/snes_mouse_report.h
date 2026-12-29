// SNES mouse report encoding. Platform independent.
//
// A report is held as a 32-bit word whose most significant bit is the first
// bit sent to the console. Bits are logical (1 = 1); inverting them for the
// active-low data line is the serializer's job.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SNES_MOUSE_SENSITIVITY_COUNT 3
#define SNES_MOUSE_MAX_MAGNITUDE 127

typedef struct {
    int32_t dx; // positive = right
    int32_t dy; // positive = down
    bool left;
    bool right;
    uint8_t sensitivity; // 0..2
    bool apply_sensitivity_curve;
} snes_mouse_fields_t;

// The direction bits the real mouse repeats when an axis reports no motion.
// Zero-initialize before the first report.
typedef struct {
    uint8_t x_sign;
    uint8_t y_sign;
} snes_mouse_signs_t;

// Map a raw magnitude through the original mouse's response at `sensitivity`.
// Setting 0 is linear; settings 1 and 2 follow the table measured on hardware.
uint8_t snes_mouse_apply_curve(uint8_t magnitude, uint8_t sensitivity);

uint32_t snes_mouse_build_report(const snes_mouse_fields_t *fields, snes_mouse_signs_t *signs);
