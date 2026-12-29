#include "hid_gamepad_layout.h"

#include <stddef.h>
#include <string.h>

#include "input_pad.h"

#define USAGE_JOYSTICK 0x00010004u
#define USAGE_GAMEPAD 0x00010005u
#define USAGE_X 0x00010030u
#define USAGE_Y 0x00010031u
#define USAGE_HAT 0x00010039u
#define USAGE_DPAD_UP 0x00010090u // then down, right and left
#define USAGE_BUTTON_1 0x00090001u

#define DPAD_BUTTONS 4
#define HAT_POSITIONS 8

static bool complete(const hid_gamepad_layout_t *layout) {
    bool button = false;
    bool dpad = true;
    for (int i = 0; i < HID_GAMEPAD_BUTTONS; i++) {
        button = button || layout->buttons[i].size != 0;
    }
    for (int i = 0; i < DPAD_BUTTONS; i++) {
        dpad = dpad && layout->dpad[i].size != 0;
    }
    return button && (dpad || layout->hat.field.size != 0
                      || (layout->x.field.size != 0 && layout->y.field.size != 0));
}

static void set_axis(hid_gamepad_axis_t *axis, const hid_input_t *input) {
    // Cheap pads (0079:0011 and relatives) describe four X axes in a row, and only
    // the last is real. A second stick that also calls itself X and Y doesn't
    // directly follow the first X, so there the first one counts.
    bool repeated = axis->field.size != 0
                 && input->position.bit == axis->field.bit + axis->field.size;
    if (axis->field.size == 0 || repeated) {
        axis->field = input->position;
        axis->min = input->logical_min;
        axis->max = input->logical_max;
    }
}

static void add_field(void *context, const hid_input_t *input) {
    hid_gamepad_layout_t *layout = context;
    hid_field_t *button = NULL;
    hid_gamepad_axis_t *axis = NULL;

    if (input->application != USAGE_JOYSTICK && input->application != USAGE_GAMEPAD) {
        return;
    }
    if (input->usage >= USAGE_BUTTON_1 && input->usage < USAGE_BUTTON_1 + HID_GAMEPAD_BUTTONS) {
        button = &layout->buttons[input->usage - USAGE_BUTTON_1];
    } else if (input->usage >= USAGE_DPAD_UP && input->usage < USAGE_DPAD_UP + DPAD_BUTTONS) {
        button = &layout->dpad[input->usage - USAGE_DPAD_UP];
    } else if (!input->relative && input->logical_max > input->logical_min) {
        if (input->usage == USAGE_X) {
            axis = &layout->x;
        } else if (input->usage == USAGE_Y) {
            axis = &layout->y;
        } else if (input->usage == USAGE_HAT) {
            axis = &layout->hat;
        }
    }
    if (button == NULL && axis == NULL) {
        return;
    }

    if (layout->report_id != input->report_id) {
        if (complete(layout)) {
            return; // the first whole gamepad wins
        }
        memset(layout, 0, sizeof(*layout));
        layout->report_id = input->report_id;
    }
    if (axis == &layout->hat) {
        if (axis->field.size == 0) {
            axis->field = input->position;
            axis->min = input->logical_min;
            axis->max = input->logical_max;
        }
    } else if (axis != NULL) {
        set_axis(axis, input);
    } else if (button->size == 0) {
        *button = input->position;
    }
}

bool hid_gamepad_layout_parse(const uint8_t *desc, uint16_t len, hid_gamepad_layout_t *out) {
    hid_gamepad_layout_t layout;
    memset(&layout, 0, sizeof(layout));
    if (!hid_descriptor_walk(desc, len, add_field, &layout) || !complete(&layout)) {
        return false;
    }
    *out = layout;
    return true;
}

static int64_t axis_value(const uint8_t *report, const hid_gamepad_axis_t *axis) {
    return axis->min < 0 ? hid_field_signed(report, axis->field)
                         : (int64_t)hid_field_unsigned(report, axis->field);
}

// 64-bit because a descriptor may claim any 32-bit range.
static int32_t read_axis(const uint8_t *report, const hid_gamepad_axis_t *axis) {
    if (axis->field.size == 0) {
        return 0;
    }
    int64_t value = axis_value(report, axis);
    if (value < axis->min) {
        value = axis->min;
    } else if (value > axis->max) {
        value = axis->max;
    }
    int64_t span = (int64_t)axis->max - axis->min;
    int64_t from_center = 2 * (value - axis->min) - span;
    return (int32_t)(from_center * HID_GAMEPAD_AXIS_ONE / span);
}

// Clockwise from up. Any value outside the logical range means centered.
static uint16_t read_hat(const uint8_t *report, const hid_gamepad_axis_t *hat) {
    static const uint16_t positions[HAT_POSITIONS] = {
        PAD_UP, PAD_UP | PAD_RIGHT, PAD_RIGHT, PAD_DOWN | PAD_RIGHT,
        PAD_DOWN, PAD_DOWN | PAD_LEFT, PAD_LEFT, PAD_UP | PAD_LEFT,
    };
    if (hat->field.size == 0) {
        return 0;
    }
    int64_t value = axis_value(report, hat);
    int64_t steps = (int64_t)hat->max - hat->min + 1;
    if (value < hat->min || value > hat->max
        || (steps != HAT_POSITIONS && steps != HAT_POSITIONS / 2)) {
        return 0;
    }
    return positions[(value - hat->min) * (HAT_POSITIONS / steps)];
}

static bool fits(const hid_gamepad_layout_t *layout, uint16_t len) {
    for (int i = 0; i < HID_GAMEPAD_BUTTONS; i++) {
        if (!hid_field_fits(layout->buttons[i], len)) {
            return false;
        }
    }
    for (int i = 0; i < DPAD_BUTTONS; i++) {
        if (!hid_field_fits(layout->dpad[i], len)) {
            return false;
        }
    }
    return hid_field_fits(layout->hat.field, len) && hid_field_fits(layout->x.field, len)
        && hid_field_fits(layout->y.field, len);
}

bool hid_gamepad_layout_decode(const hid_gamepad_layout_t *layout, const uint8_t *report,
                               uint16_t len, hid_gamepad_sample_t *out) {
    static const uint16_t dpad_bits[DPAD_BUTTONS] = {PAD_UP, PAD_DOWN, PAD_RIGHT, PAD_LEFT};

    if (len == 0 || (layout->report_id != 0 && report[0] != layout->report_id)
        || !fits(layout, len)) {
        return false;
    }
    out->buttons = 0;
    for (int i = 0; i < HID_GAMEPAD_BUTTONS; i++) {
        if (hid_field_unsigned(report, layout->buttons[i]) != 0) {
            out->buttons |= (uint32_t)1 << i;
        }
    }
    out->directions = read_hat(report, &layout->hat);
    for (int i = 0; i < DPAD_BUTTONS; i++) {
        if (hid_field_unsigned(report, layout->dpad[i]) != 0) {
            out->directions |= dpad_bits[i];
        }
    }
    out->x = read_axis(report, &layout->x);
    out->y = read_axis(report, &layout->y);
    return true;
}
