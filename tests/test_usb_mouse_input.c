#include "check.h"
#include "usb_mouse_input.h"

// Buttons, X, Y, one byte each.
static const hid_mouse_layout_t plain_layout = {
    .left = {0, 1}, .right = {1, 1}, .x = {8, 8}, .y = {16, 8},
};

static input_mouse_t make_mouse(void) {
    input_mouse_t mouse;
    input_mouse_config_t config = input_mouse_default_config();
    input_mouse_init(&mouse, &config);
    return mouse;
}

static void test_report_reaches_input_state(void) {
    usb_mouse_input_t usb = {0};
    input_mouse_t mouse = make_mouse();
    static const uint8_t data[] = {0x06, 0x02, 0xFF}; // right + middle

    CHECK(usb_mouse_input_mount(&usb, 1, 0, &plain_layout));
    usb_mouse_input_report(&usb, &mouse, 1, 0, data, sizeof(data));

    input_mouse_sample_t sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, 2);
    CHECK_EQ(sample.dy, -1);
    CHECK_EQ(sample.buttons, INPUT_BUTTON_RIGHT); // the middle button has no SNES bit
}

static void test_short_report_is_ignored(void) {
    usb_mouse_input_t usb = {0};
    input_mouse_t mouse = make_mouse();
    static const uint8_t data[] = {0x01, 0x05};

    CHECK(usb_mouse_input_mount(&usb, 1, 0, &plain_layout));
    usb_mouse_input_report(&usb, &mouse, 1, 0, data, sizeof(data));

    input_mouse_sample_t sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.buttons, 0);
    CHECK_EQ(sample.dx, 0);
}

static void test_second_mouse_does_not_interfere(void) {
    usb_mouse_input_t usb = {0};
    input_mouse_t mouse = make_mouse();
    static const uint8_t press[] = {0x01, 0x05, 0x05};
    static const uint8_t other[] = {0x00, 0x09, 0x09};

    CHECK(usb_mouse_input_mount(&usb, 1, 0, &plain_layout));
    CHECK(!usb_mouse_input_mount(&usb, 2, 0, &plain_layout));

    usb_mouse_input_report(&usb, &mouse, 1, 0, press, sizeof(press));
    usb_mouse_input_report(&usb, &mouse, 2, 0, other, sizeof(other));
    usb_mouse_input_report(&usb, &mouse, 1, 1, other, sizeof(other));

    input_mouse_sample_t sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, 5);
    CHECK_EQ(sample.buttons, INPUT_BUTTON_LEFT);

    // Unmounting the non-owner changes nothing.
    usb_mouse_input_unmount(&usb, &mouse, 2, 0);
    CHECK(usb.owned);
    CHECK_EQ(input_mouse_take(&mouse, 127).buttons, INPUT_BUTTON_LEFT);
}

static void test_disconnect_releases_and_frees_ownership(void) {
    usb_mouse_input_t usb = {0};
    input_mouse_t mouse = make_mouse();
    static const uint8_t press[] = {0x03, 0x20, 0x20};

    CHECK(usb_mouse_input_mount(&usb, 1, 0, &plain_layout));
    usb_mouse_input_report(&usb, &mouse, 1, 0, press, sizeof(press));
    usb_mouse_input_unmount(&usb, &mouse, 1, 0);

    input_mouse_sample_t sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.buttons, 0);
    CHECK_EQ(sample.dx, 0);
    CHECK_EQ(sample.dy, 0);

    CHECK(usb_mouse_input_mount(&usb, 3, 1, &plain_layout));
}

int main(void) {
    test_report_reaches_input_state();
    test_short_report_is_ignored();
    test_second_mouse_does_not_interfere();
    test_disconnect_releases_and_frees_ownership();
    return CHECK_RESULT();
}
