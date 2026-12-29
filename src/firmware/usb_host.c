// TinyUSB host callbacks. They run from tuh_task() on core 0.
#include "usb_host.h"

#include <stdio.h>

#include "tusb.h"

#include "console_output.h"
#include "output_select.h"
#include "usb_gamepad_input.h"
#include "usb_mouse_input.h"
#include "xinput_host.h"
#include "xinput_report.h"

// Stands in for the HID instance number, which stays below CFG_TUH_HID.
#define XINPUT_INSTANCE 0xff

static input_mouse_t *shared_mouse;
static input_pad_t *shared_pad;
static critical_section_t *shared_lock;
static usb_mouse_input_t usb_mouse;
static usb_gamepad_input_t usb_gamepad;
static input_pad_map_t pad_map;
static output_select_t output;

void usb_host_init(input_mouse_t *mouse, input_pad_t *pad, critical_section_t *lock) {
    shared_mouse = mouse;
    shared_pad = pad;
    shared_lock = lock;
    // TinyUSB asks for the boot protocol by default, ignores a refusal and then
    // reports it as active. The report protocol is every device's native state,
    // and its layout is in the report descriptor.
    tuh_hid_set_default_protocol(HID_PROTOCOL_REPORT);
}

static void update_output(void) {
    console_output_set_protocol(output_select_protocol(&output));
}

void usb_host_configure(output_protocol_t mouse_output, output_protocol_t pad_output,
                        const input_pad_map_t *map) {
    pad_map = *map;
    output.output[INPUT_SOURCE_MOUSE] = mouse_output;
    output.output[INPUT_SOURCE_PAD] = pad_output;
    update_output();
}

bool usb_host_mouse_id(uint16_t *vid, uint16_t *pid) {
    return usb_mouse.owned && tuh_vid_pid_get(usb_mouse.dev_addr, vid, pid);
}

bool usb_host_gamepad_id(uint16_t *vid, uint16_t *pid, uint32_t *buttons) {
    *buttons = usb_gamepad.buttons;
    return usb_gamepad.owned && tuh_vid_pid_get(usb_gamepad.dev_addr, vid, pid);
}

static void print_hex(const char *label, const uint8_t *data, uint16_t len) {
    printf("%s (%u):", label, len);
    for (uint16_t i = 0; i < len; i++) {
        printf(" %02x", data[i]);
    }
    printf("\n");
}

void tuh_hid_mount_cb(uint8_t dev_addr, uint8_t instance, uint8_t const *desc_report, uint16_t desc_len) {
    uint16_t vid = 0;
    uint16_t pid = 0;
    tuh_vid_pid_get(dev_addr, &vid, &pid);
    uint8_t protocol = tuh_hid_interface_protocol(dev_addr, instance);

    printf("hid mount: dev %u instance %u vid %04x pid %04x itf_protocol %u\n",
           dev_addr, instance, vid, pid, protocol);
    print_hex("report descriptor", desc_report, desc_len);

    hid_mouse_layout_t mouse_layout;
    hid_gamepad_layout_t gamepad_layout;
    if (protocol == HID_ITF_PROTOCOL_MOUSE
        && hid_mouse_layout_parse(desc_report, desc_len, &mouse_layout)) {
        if (!usb_mouse_input_mount(&usb_mouse, dev_addr, instance, &mouse_layout)) {
            printf("another mouse owns the input, ignoring\n");
            return;
        }
        printf("using it as the mouse\n");
        output_select_attach(&output, INPUT_SOURCE_MOUSE);
    } else if (hid_gamepad_layout_parse(desc_report, desc_len, &gamepad_layout)) {
        if (!usb_gamepad_input_mount(&usb_gamepad, dev_addr, instance, &gamepad_layout)) {
            printf("another gamepad owns the input, ignoring\n");
            return;
        }
        printf("using it as the gamepad\n");
        output_select_attach(&output, INPUT_SOURCE_PAD);
    } else {
        printf("not a usable mouse or gamepad, ignoring\n");
        return;
    }
    update_output();
    tuh_hid_receive_report(dev_addr, instance);
}

void tuh_hid_umount_cb(uint8_t dev_addr, uint8_t instance) {
    printf("hid unmount: dev %u instance %u\n", dev_addr, instance);
    critical_section_enter_blocking(shared_lock);
    usb_mouse_input_unmount(&usb_mouse, shared_mouse, dev_addr, instance);
    critical_section_exit(shared_lock);
    if (!usb_mouse.owned) {
        output_select_detach(&output, INPUT_SOURCE_MOUSE);
    }
    if (usb_gamepad_input_unmount(&usb_gamepad, shared_pad, dev_addr, instance)) {
        output_select_detach(&output, INPUT_SOURCE_PAD);
    }
    update_output();
}

static void gamepad_pressed(uint32_t buttons_before) {
    if (usb_gamepad.buttons & ~buttons_before) {
        output_select_press(&output, INPUT_SOURCE_PAD);
        update_output();
    }
}

void tuh_hid_report_received_cb(uint8_t dev_addr, uint8_t instance, uint8_t const *report, uint16_t len) {
#ifdef LATCHLINK_LOG_REPORTS
    print_hex("report", report, len);
#endif
    // Only this core writes the button state, so it can be read without the lock.
    uint8_t mouse_before = shared_mouse->held;
    uint32_t gamepad_before = usb_gamepad.buttons;

    critical_section_enter_blocking(shared_lock);
    usb_mouse_input_report(&usb_mouse, shared_mouse, dev_addr, instance, report, len);
    critical_section_exit(shared_lock);
    usb_gamepad_input_report(&usb_gamepad, &pad_map, shared_pad, dev_addr, instance, report, len);

    if (shared_mouse->held & ~mouse_before) {
        output_select_press(&output, INPUT_SOURCE_MOUSE);
        update_output();
    }
    gamepad_pressed(gamepad_before);

    tuh_hid_receive_report(dev_addr, instance);
}

bool xinput_host_mount_cb(uint8_t dev_addr) {
    uint16_t vid = 0;
    uint16_t pid = 0;
    tuh_vid_pid_get(dev_addr, &vid, &pid);
    printf("xinput mount: dev %u vid %04x pid %04x\n", dev_addr, vid, pid);
    if (!usb_gamepad_input_mount(&usb_gamepad, dev_addr, XINPUT_INSTANCE, NULL)) {
        printf("another gamepad owns the input, ignoring\n");
        return false;
    }
    output_select_attach(&output, INPUT_SOURCE_PAD);
    update_output();
    return true;
}

void xinput_host_umount_cb(uint8_t dev_addr) {
    printf("xinput unmount: dev %u\n", dev_addr);
    if (usb_gamepad_input_unmount(&usb_gamepad, shared_pad, dev_addr, XINPUT_INSTANCE)) {
        output_select_detach(&output, INPUT_SOURCE_PAD);
        update_output();
    }
}

void xinput_host_report_cb(uint8_t dev_addr, const uint8_t *report, uint16_t len) {
#ifdef LATCHLINK_LOG_REPORTS
    print_hex("xinput report", report, len);
#endif
    uint32_t before = usb_gamepad.buttons;
    hid_gamepad_sample_t sample;
    if (xinput_report_decode(report, len, &sample)) {
        usb_gamepad_input_sample(&usb_gamepad, &pad_map, shared_pad, dev_addr, XINPUT_INSTANCE,
                                 &sample);
        gamepad_pressed(before);
    }
}
