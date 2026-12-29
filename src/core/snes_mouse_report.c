#include "snes_mouse_report.h"

#include "console_ram.h"

// https://www.nesdev.org/wiki/Super_NES_Mouse#Sensitivity
static const uint8_t CONSOLE_RAM_DATA("sensitivity_curve") sensitivity_curve[2][8] = {
    {0, 1, 2, 3, 8, 10, 12, 21},
    {0, 1, 4, 9, 12, 20, 24, 28},
};

uint8_t CONSOLE_RAM_FUNC(snes_mouse_apply_curve)(uint8_t magnitude, uint8_t sensitivity) {
    if (sensitivity == 0 || sensitivity >= SNES_MOUSE_SENSITIVITY_COUNT) {
        return magnitude;
    }
    return sensitivity_curve[sensitivity - 1][magnitude > 7 ? 7 : magnitude];
}

// Sign-and-magnitude, not two's complement. An axis with no motion repeats the
// last sign it used.
static uint8_t CONSOLE_RAM_FUNC(encode_axis)(int32_t delta, uint8_t sensitivity, bool apply_curve, uint8_t *sign) {
    uint8_t magnitude;
    if (delta >= SNES_MOUSE_MAX_MAGNITUDE || delta <= -SNES_MOUSE_MAX_MAGNITUDE) {
        magnitude = SNES_MOUSE_MAX_MAGNITUDE;
    } else {
        magnitude = (uint8_t)(delta < 0 ? -delta : delta);
    }

    if (magnitude != 0) {
        *sign = delta < 0 ? 0x80 : 0x00;
    }
    if (apply_curve) {
        magnitude = snes_mouse_apply_curve(magnitude, sensitivity);
    }
    return *sign | magnitude;
}

uint32_t CONSOLE_RAM_FUNC(snes_mouse_build_report)(const snes_mouse_fields_t *fields, snes_mouse_signs_t *signs) {
    uint8_t status = 0x01 | (uint8_t)((fields->sensitivity & 3) << 4)
                          | (fields->left ? 0x40 : 0)
                          | (fields->right ? 0x80 : 0);
    uint8_t y = encode_axis(fields->dy, fields->sensitivity,
                            fields->apply_sensitivity_curve, &signs->y_sign);
    uint8_t x = encode_axis(fields->dx, fields->sensitivity,
                            fields->apply_sensitivity_curve, &signs->x_sign);

    return ((uint32_t)status << 16) | ((uint32_t)y << 8) | x;
}
