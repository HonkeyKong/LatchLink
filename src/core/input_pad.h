// Normalized gamepad state in terms of the SNES controller's buttons. Platform
// independent.
#pragma once

#include <stdbool.h>
#include <stdint.h>

// In the order the SNES controller sends them, first bit highest.
#define PAD_B 0x8000
#define PAD_Y 0x4000
#define PAD_SELECT 0x2000
#define PAD_START 0x1000
#define PAD_UP 0x0800
#define PAD_DOWN 0x0400
#define PAD_LEFT 0x0200
#define PAD_RIGHT 0x0100
#define PAD_A 0x0080
#define PAD_X 0x0040
#define PAD_L 0x0020
#define PAD_R 0x0010

// Stored in flash in this order, so don't rearrange it.
typedef enum {
    PAD_MAP_B,
    PAD_MAP_Y,
    PAD_MAP_SELECT,
    PAD_MAP_START,
    PAD_MAP_A,
    PAD_MAP_X,
    PAD_MAP_L,
    PAD_MAP_R,
    PAD_MAP_COUNT
} pad_map_index_t;

#define PAD_MAP_SOURCE_MAX 32

// The USB button that presses each controller button, counted from 1 like HID
// button usages. 0 = none.
typedef struct {
    uint8_t source[PAD_MAP_COUNT];
} input_pad_map_t;

// One writer and one reader on different cores need no lock: the state is a
// single halfword, which the RP2040 loads and stores whole.
typedef struct {
    volatile uint16_t held;
} input_pad_t;

input_pad_map_t input_pad_default_map(void);
bool input_pad_map_valid(const input_pad_map_t *map);

// `buttons` has USB button 1 in bit 0. `directions` is any of PAD_UP to
// PAD_RIGHT; opposite ones cancel, because a real D-pad can't press both and some
// games misbehave when they see it.
uint16_t input_pad_apply_map(const input_pad_map_t *map, uint32_t buttons, uint16_t directions);
