// Normalized relative-mouse state, independent of where the input came from.
// Platform independent and not thread safe: when producer and consumer run on
// different cores the caller holds a lock around every call.
//
// Gamepads have their own state in input_pad.h; absolute axes must not feed these
// motion accumulators.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define INPUT_BUTTON_LEFT 0x01
#define INPUT_BUTTON_RIGHT 0x02

// Sub-count fixed point, so slow movement at small scales still accumulates.
#define INPUT_FRAC_BITS 8
#define INPUT_ONE (1 << INPUT_FRAC_BITS)

typedef struct {
    int32_t scale_q8;    // counts out per count in, 256 = 1:1
    bool swap_xy;        // applied before the inversions
    bool invert_x;
    bool invert_y;
    int32_t max_pending; // backlog limit per axis in counts; excess is discarded
} input_mouse_config_t;

typedef struct {
    input_mouse_config_t config;
    int32_t x_q8;
    int32_t y_q8;
    uint8_t held;
    uint8_t pressed_since_take; // presses too short to span two reads
} input_mouse_t;

// One report's worth of motion and buttons.
typedef struct {
    int32_t dx;
    int32_t dy;
    uint8_t buttons;
    uint8_t pressed; // the part of `buttons` that a held state won't resend
} input_mouse_sample_t;

input_mouse_config_t input_mouse_default_config(void);
void input_mouse_init(input_mouse_t *mouse, const input_mouse_config_t *config);

void input_mouse_add_motion(input_mouse_t *mouse, int32_t dx, int32_t dy);
void input_mouse_set_buttons(input_mouse_t *mouse, uint8_t buttons);

// Release buttons and drop pending motion, e.g. when the source goes away.
void input_mouse_clear(input_mouse_t *mouse);

// Remove up to `max_counts` whole counts per axis. Fractions stay pending.
input_mouse_sample_t input_mouse_take(input_mouse_t *mouse, int32_t max_counts);

// Return counts and presses that a console never finished reading.
void input_mouse_restore(input_mouse_t *mouse, int32_t dx, int32_t dy, uint8_t pressed);
