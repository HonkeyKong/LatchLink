#include "input_state.h"

#include <string.h>

#include "console_ram.h"

input_mouse_config_t input_mouse_default_config(void) {
    input_mouse_config_t config = {
        .scale_q8 = INPUT_ONE,
        .swap_xy = false,
        .invert_x = false,
        .invert_y = false,
        // One full report. A fast spin saturates instead of leaving a queue
        // that keeps moving the marble after the ball has stopped.
        .max_pending = 127,
    };
    return config;
}

void input_mouse_init(input_mouse_t *mouse, const input_mouse_config_t *config) {
    memset(mouse, 0, sizeof(*mouse));
    mouse->config = *config;
}

static int32_t CONSOLE_RAM_FUNC(saturating_add)(int32_t pending, int64_t delta, int32_t limit_counts) {
    int64_t limit = (int64_t)limit_counts * INPUT_ONE;
    int64_t sum = (int64_t)pending + delta;
    if (sum > limit) {
        return (int32_t)limit;
    }
    if (sum < -limit) {
        return (int32_t)-limit;
    }
    return (int32_t)sum;
}

void input_mouse_add_motion(input_mouse_t *mouse, int32_t dx, int32_t dy) {
    const input_mouse_config_t *config = &mouse->config;

    if (config->swap_xy) {
        int32_t swap = dx;
        dx = dy;
        dy = swap;
    }

    int64_t x = (int64_t)dx * config->scale_q8;
    int64_t y = (int64_t)dy * config->scale_q8;
    if (config->invert_x) {
        x = -x;
    }
    if (config->invert_y) {
        y = -y;
    }

    mouse->x_q8 = saturating_add(mouse->x_q8, x, config->max_pending);
    mouse->y_q8 = saturating_add(mouse->y_q8, y, config->max_pending);
}

void input_mouse_set_buttons(input_mouse_t *mouse, uint8_t buttons) {
    mouse->pressed_since_take |= (uint8_t)(buttons & ~mouse->held);
    mouse->held = buttons;
}

void input_mouse_clear(input_mouse_t *mouse) {
    mouse->x_q8 = 0;
    mouse->y_q8 = 0;
    mouse->held = 0;
    mouse->pressed_since_take = 0;
}

static int32_t CONSOLE_RAM_FUNC(take_axis)(int32_t *pending, int32_t max_counts) {
    int32_t counts = *pending / INPUT_ONE; // truncates toward zero
    if (counts > max_counts) {
        counts = max_counts;
    } else if (counts < -max_counts) {
        counts = -max_counts;
    }
    *pending -= counts * INPUT_ONE;
    return counts;
}

input_mouse_sample_t CONSOLE_RAM_FUNC(input_mouse_take)(input_mouse_t *mouse, int32_t max_counts) {
    input_mouse_sample_t sample = {
        .dx = take_axis(&mouse->x_q8, max_counts),
        .dy = take_axis(&mouse->y_q8, max_counts),
        .buttons = (uint8_t)(mouse->held | mouse->pressed_since_take),
        .pressed = mouse->pressed_since_take,
    };
    mouse->pressed_since_take = 0;
    return sample;
}

void CONSOLE_RAM_FUNC(input_mouse_restore)(input_mouse_t *mouse, int32_t dx, int32_t dy, uint8_t pressed) {
    int32_t limit = mouse->config.max_pending;
    mouse->x_q8 = saturating_add(mouse->x_q8, (int64_t)dx * INPUT_ONE, limit);
    mouse->y_q8 = saturating_add(mouse->y_q8, (int64_t)dy * INPUT_ONE, limit);
    mouse->pressed_since_take |= pressed;
}
