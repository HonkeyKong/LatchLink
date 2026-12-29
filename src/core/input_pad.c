#include "input_pad.h"

// The numbering most HID gamepads share, from the PlayStation controllers:
// square, cross, circle, triangle, L1, R1, L2, R2, select, start. Buttons are
// matched by position, so cross is the SNES controller's B.
input_pad_map_t input_pad_default_map(void) {
    input_pad_map_t map = {
        .source = {
            [PAD_MAP_B] = 2,
            [PAD_MAP_Y] = 1,
            [PAD_MAP_SELECT] = 9,
            [PAD_MAP_START] = 10,
            [PAD_MAP_A] = 3,
            [PAD_MAP_X] = 4,
            [PAD_MAP_L] = 5,
            [PAD_MAP_R] = 6,
        },
    };
    return map;
}

bool input_pad_map_valid(const input_pad_map_t *map) {
    for (int i = 0; i < PAD_MAP_COUNT; i++) {
        if (map->source[i] > PAD_MAP_SOURCE_MAX) {
            return false;
        }
    }
    return true;
}

uint16_t input_pad_apply_map(const input_pad_map_t *map, uint32_t buttons, uint16_t directions) {
    static const uint16_t pad_bits[PAD_MAP_COUNT] = {
        PAD_B, PAD_Y, PAD_SELECT, PAD_START, PAD_A, PAD_X, PAD_L, PAD_R,
    };
    uint16_t held = 0;
    for (int i = 0; i < PAD_MAP_COUNT; i++) {
        uint8_t source = map->source[i];
        if (source != 0 && (buttons >> (source - 1) & 1) != 0) {
            held |= pad_bits[i];
        }
    }

    if ((directions & PAD_UP) && (directions & PAD_DOWN)) {
        directions &= (uint16_t)~(PAD_UP | PAD_DOWN);
    }
    if ((directions & PAD_LEFT) && (directions & PAD_RIGHT)) {
        directions &= (uint16_t)~(PAD_LEFT | PAD_RIGHT);
    }
    return held | directions;
}
