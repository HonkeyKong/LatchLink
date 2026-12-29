#include "usb_mouse_input.h"

static bool is_owner(const usb_mouse_input_t *usb, uint8_t dev_addr, uint8_t instance) {
    return usb->owned && usb->dev_addr == dev_addr && usb->instance == instance;
}

bool usb_mouse_input_mount(usb_mouse_input_t *usb, uint8_t dev_addr, uint8_t instance,
                           const hid_mouse_layout_t *layout) {
    if (usb->owned) {
        return false;
    }
    usb->owned = true;
    usb->dev_addr = dev_addr;
    usb->instance = instance;
    usb->layout = *layout;
    return true;
}

void usb_mouse_input_unmount(usb_mouse_input_t *usb, input_mouse_t *mouse,
                             uint8_t dev_addr, uint8_t instance) {
    if (is_owner(usb, dev_addr, instance)) {
        usb->owned = false;
        input_mouse_clear(mouse);
    }
}

void usb_mouse_input_report(const usb_mouse_input_t *usb, input_mouse_t *mouse,
                            uint8_t dev_addr, uint8_t instance,
                            const uint8_t *data, uint16_t len) {
    hid_mouse_sample_t report;
    if (!is_owner(usb, dev_addr, instance) || !hid_mouse_layout_decode(&usb->layout, data, len, &report)) {
        return;
    }

    uint8_t buttons = 0;
    if (report.left) {
        buttons |= INPUT_BUTTON_LEFT;
    }
    if (report.right) {
        buttons |= INPUT_BUTTON_RIGHT;
    }
    input_mouse_set_buttons(mouse, buttons);
    input_mouse_add_motion(mouse, report.dx, report.dy);
}
