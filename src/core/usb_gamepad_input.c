#include "usb_gamepad_input.h"

#include <stddef.h>
#include <string.h>

// The stick doubles as a D-pad. A direction is released closer to the center than
// it is pressed, so a noisy stick can't flicker.
#define STICK_PRESS (HID_GAMEPAD_AXIS_ONE / 2)
#define STICK_RELEASE (HID_GAMEPAD_AXIS_ONE * 3 / 8)

static bool is_owner(const usb_gamepad_input_t *usb, uint8_t dev_addr, uint8_t instance) {
    return usb->owned && usb->dev_addr == dev_addr && usb->instance == instance;
}

bool usb_gamepad_input_mount(usb_gamepad_input_t *usb, uint8_t dev_addr, uint8_t instance,
                             const hid_gamepad_layout_t *layout) {
    if (usb->owned) {
        return false;
    }
    usb->owned = true;
    usb->dev_addr = dev_addr;
    usb->instance = instance;
    if (layout != NULL) {
        usb->layout = *layout;
    } else {
        memset(&usb->layout, 0, sizeof(usb->layout));
    }
    usb->stick = 0;
    usb->buttons = 0;
    return true;
}

bool usb_gamepad_input_unmount(usb_gamepad_input_t *usb, input_pad_t *pad,
                               uint8_t dev_addr, uint8_t instance) {
    if (!is_owner(usb, dev_addr, instance)) {
        return false;
    }
    usb->owned = false;
    usb->stick = 0;
    usb->buttons = 0;
    pad->held = 0;
    return true;
}

static uint16_t stick_axis(uint16_t held, int32_t value, uint16_t negative, uint16_t positive) {
    if (value <= -((held & negative) ? STICK_RELEASE : STICK_PRESS)) {
        return negative;
    }
    if (value >= ((held & positive) ? STICK_RELEASE : STICK_PRESS)) {
        return positive;
    }
    return 0;
}

bool usb_gamepad_input_sample(usb_gamepad_input_t *usb, const input_pad_map_t *map,
                              input_pad_t *pad, uint8_t dev_addr, uint8_t instance,
                              const hid_gamepad_sample_t *sample) {
    if (!is_owner(usb, dev_addr, instance)) {
        return false;
    }
    usb->stick = stick_axis(usb->stick, sample->x, PAD_LEFT, PAD_RIGHT)
               | stick_axis(usb->stick, sample->y, PAD_UP, PAD_DOWN);
    usb->buttons = sample->buttons;
    pad->held = input_pad_apply_map(map, sample->buttons, sample->directions | usb->stick);
    return true;
}

bool usb_gamepad_input_report(usb_gamepad_input_t *usb, const input_pad_map_t *map,
                              input_pad_t *pad, uint8_t dev_addr, uint8_t instance,
                              const uint8_t *data, uint16_t len) {
    hid_gamepad_sample_t sample;
    return is_owner(usb, dev_addr, instance)
        && hid_gamepad_layout_decode(&usb->layout, data, len, &sample)
        && usb_gamepad_input_sample(usb, map, pad, dev_addr, instance, &sample);
}
