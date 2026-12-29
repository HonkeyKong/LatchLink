#include <string.h>

#include "check.h"
#include "usb_gamepad_input.h"
#include "xinput_report.h"

#define REPORT_SIZE 20
#define INSTANCE 0xff

static void neutral(uint8_t report[REPORT_SIZE]) {
    memset(report, 0, REPORT_SIZE);
    report[1] = REPORT_SIZE;
}

// Through the default map to the SNES controller, by position.
static void test_buttons_with_default_map(void) {
    static const struct {
        uint8_t offset;
        uint8_t value;
        uint16_t expected;
    } cases[] = {
        {2, 0x01, PAD_UP}, {2, 0x02, PAD_DOWN}, {2, 0x04, PAD_LEFT}, {2, 0x08, PAD_RIGHT},
        {2, 0x10, PAD_START}, {2, 0x20, PAD_SELECT}, {2, 0x40, 0}, {2, 0x80, 0},
        {3, 0x01, PAD_L}, {3, 0x02, PAD_R}, {3, 0x04, 0}, {3, 0x08, 0},
        {3, 0x10, PAD_B}, {3, 0x20, PAD_A}, {3, 0x40, PAD_Y}, {3, 0x80, PAD_X},
        {4, 0xff, 0}, {5, 0xff, 0},
        {7, 0x7f, PAD_RIGHT}, {7, 0x80, PAD_LEFT}, {9, 0x7f, PAD_UP}, {9, 0x80, PAD_DOWN},
        {11, 0x7f, 0}, {13, 0x7f, 0}, // right stick
    };
    usb_gamepad_input_t usb = {0};
    input_pad_t pad = {0};
    input_pad_map_t map = input_pad_default_map();
    CHECK(usb_gamepad_input_mount(&usb, 1, INSTANCE, NULL));

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        uint8_t report[REPORT_SIZE];
        hid_gamepad_sample_t sample;
        neutral(report);
        report[cases[i].offset] = cases[i].value;
        CHECK(xinput_report_decode(report, sizeof(report), &sample));
        CHECK(usb_gamepad_input_sample(&usb, &map, &pad, 1, INSTANCE, &sample));
        CHECK_EQ(pad.held, cases[i].expected);
    }
    hid_gamepad_sample_t held = {.buttons = 2};
    CHECK(!usb_gamepad_input_sample(&usb, &map, &pad, 1, 0, &held));
    CHECK(!usb_gamepad_input_sample(&usb, &map, &pad, 2, INSTANCE, &held));
}

static void test_ranges(void) {
    uint8_t report[REPORT_SIZE];
    hid_gamepad_sample_t sample;
    neutral(report);
    CHECK(xinput_report_decode(report, sizeof(report), &sample));
    CHECK_EQ(sample.buttons, 0);
    CHECK_EQ(sample.x, 0);
    CHECK_EQ(sample.y, 0);

    report[7] = 0x80; // -32768 on both axes
    report[9] = 0x80;
    report[4] = 63;
    report[5] = 64;
    CHECK(xinput_report_decode(report, sizeof(report), &sample));
    CHECK_EQ(sample.x, -HID_GAMEPAD_AXIS_ONE);
    CHECK_EQ(sample.y, HID_GAMEPAD_AXIS_ONE);
    CHECK_EQ(sample.buttons, 1u << 7); // RT is button 8

    report[2] = 0xff;
    report[3] = 0xff;
    report[4] = 0xff;
    CHECK(xinput_report_decode(report, sizeof(report), &sample));
    CHECK_EQ(sample.buttons, 0x1fff);
}

static void test_ignores_other_messages(void) {
    uint8_t report[REPORT_SIZE];
    hid_gamepad_sample_t sample;
    neutral(report);
    CHECK(!xinput_report_decode((uint8_t[]){0x01, 0x03, 0x06}, 3, &sample)); // light status
    CHECK(!xinput_report_decode(report, 9, &sample));
    CHECK(!xinput_report_decode(report, 0, &sample));
    report[0] = 0x01;
    CHECK(!xinput_report_decode(report, sizeof(report), &sample));
}

int main(void) {
    test_buttons_with_default_map();
    test_ranges();
    test_ignores_other_messages();
    return CHECK_RESULT();
}
