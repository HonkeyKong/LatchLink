#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "hid_gamepad_layout.h"
#include "input_pad.h"

// DragonRise 0079:0011, a cheap SNES-style pad, as documented in Linux's hid-dr.c:
// five bytes called X, X, X, X, Y, a nibble without a usage, then ten buttons.
static const uint8_t dragonrise[] = {
    0x05, 0x01, 0x09, 0x04, 0xa1, 0x01, 0xa1, 0x02, 0x75, 0x08, 0x95, 0x05, 0x15, 0x00, 0x26, 0xff,
    0x00, 0x35, 0x00, 0x46, 0xff, 0x00, 0x09, 0x30, 0x09, 0x30, 0x09, 0x30, 0x09, 0x30, 0x09, 0x31,
    0x81, 0x02, 0x75, 0x04, 0x95, 0x01, 0x25, 0x07, 0x46, 0x3b, 0x01, 0x65, 0x14, 0x09, 0x00, 0x81,
    0x42, 0x65, 0x00, 0x75, 0x01, 0x95, 0x0a, 0x25, 0x01, 0x45, 0x01, 0x05, 0x09, 0x19, 0x01, 0x29,
    0x0a, 0x81, 0x02, 0x06, 0x00, 0xff, 0x75, 0x01, 0x95, 0x0a, 0x25, 0x01, 0x45, 0x01, 0x09, 0x01,
    0x81, 0x02, 0xc0, 0xc0,
};

// Synthetic, PlayStation 4 style: report ID 1, two sticks, hat with a null state,
// 14 buttons.
static const uint8_t with_hat[] = {
    0x05, 0x01, 0x09, 0x05, 0xa1, 0x01, 0x85, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35,
    0x15, 0x00, 0x26, 0xff, 0x00, 0x75, 0x08, 0x95, 0x04, 0x81, 0x02, 0x09, 0x39, 0x15, 0x00, 0x25,
    0x07, 0x75, 0x04, 0x95, 0x01, 0x81, 0x42, 0x05, 0x09, 0x19, 0x01, 0x29, 0x0e, 0x15, 0x00, 0x25,
    0x01, 0x75, 0x01, 0x95, 0x0e, 0x81, 0x02, 0x75, 0x06, 0x95, 0x01, 0x81, 0x01, 0xc0,
};

// Synthetic: hat from 1 to 8, signed 16-bit sticks that are both called X and Y.
static const uint8_t two_sticks[] = {
    0x05, 0x01, 0x09, 0x05, 0xa1, 0x01, 0x16, 0x00, 0x80, 0x26, 0xff, 0x7f, 0x75, 0x10, 0x95, 0x02,
    0x09, 0x30, 0x09, 0x31, 0x81, 0x02, 0x09, 0x30, 0x09, 0x31, 0x81, 0x02, 0x15, 0x01, 0x25, 0x08,
    0x75, 0x08, 0x95, 0x01, 0x09, 0x39, 0x81, 0x42, 0x05, 0x09, 0x19, 0x01, 0x29, 0x08, 0x15, 0x00,
    0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02, 0xc0,
};

// Synthetic: D-pad as four buttons, no axes.
static const uint8_t dpad_buttons[] = {
    0x05, 0x01, 0x09, 0x05, 0xa1, 0x01, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x04, 0x19, 0x90,
    0x29, 0x93, 0x81, 0x02, 0x05, 0x09, 0x19, 0x01, 0x29, 0x04, 0x81, 0x02, 0xc0,
};

// Exact-size heap blocks, so the sanitizer sees any overread.
static bool parse(const uint8_t *desc, uint16_t len, hid_gamepad_layout_t *out) {
    uint8_t *exact = malloc(len != 0 ? len : 1);
    memcpy(exact, desc, len);
    bool ok = hid_gamepad_layout_parse(exact, len, out);
    free(exact);
    return ok;
}

static bool decode(const hid_gamepad_layout_t *layout, const uint8_t *data, uint16_t len,
                   hid_gamepad_sample_t *out) {
    uint8_t *exact = malloc(len != 0 ? len : 1);
    memcpy(exact, data, len);
    bool ok = hid_gamepad_layout_decode(layout, exact, len, out);
    free(exact);
    return ok;
}

static void test_repeated_x_axis(void) {
    hid_gamepad_layout_t layout;
    hid_gamepad_sample_t report;
    CHECK(parse(dragonrise, sizeof(dragonrise), &layout));
    CHECK_EQ(layout.x.field.bit, 24);
    CHECK_EQ(layout.y.field.bit, 32);

    // The unused bytes sit at an edge and must not count.
    CHECK(decode(&layout, (uint8_t[]){0x01, 0x7f, 0x7f, 0x7f, 0x7f, 0x0f, 0, 0}, 8, &report));
    CHECK_EQ(report.buttons, 0);
    CHECK_EQ(report.directions, 0);
    CHECK_EQ(report.x, -1);
    CHECK_EQ(report.y, -1);
    CHECK(decode(&layout, (uint8_t[]){0x01, 0x7f, 0x7f, 0x00, 0xff, 0x2f, 0x20, 0}, 8, &report));
    CHECK_EQ(report.x, -HID_GAMEPAD_AXIS_ONE);
    CHECK_EQ(report.y, HID_GAMEPAD_AXIS_ONE);
    CHECK_EQ(report.buttons, 1u << 1 | 1u << 9); // 2 and 10
}

static void test_hat_directions(void) {
    static const uint16_t expected[16] = {
        PAD_UP, PAD_UP | PAD_RIGHT, PAD_RIGHT, PAD_DOWN | PAD_RIGHT,
        PAD_DOWN, PAD_DOWN | PAD_LEFT, PAD_LEFT, PAD_UP | PAD_LEFT,
    };
    hid_gamepad_layout_t layout;
    hid_gamepad_sample_t report;
    CHECK(parse(with_hat, sizeof(with_hat), &layout));
    CHECK_EQ(layout.report_id, 1);
    for (uint8_t hat = 0; hat < 16; hat++) {
        uint8_t data[] = {0x01, 0x80, 0x80, 0x80, 0x80, (uint8_t)(0x20 | hat), 0x00, 0x00};
        CHECK(decode(&layout, data, sizeof(data), &report));
        CHECK_EQ(report.directions, expected[hat]);
        CHECK_EQ(report.buttons, 1u << 1);
    }
    CHECK(!decode(&layout, (uint8_t[]){0x02, 0, 0, 0, 0, 0, 0, 0}, 8, &report));
    CHECK(!decode(&layout, (uint8_t[]){0x01, 0, 0, 0, 0, 0}, 6, &report));
    CHECK(!decode(&layout, (uint8_t[]){0}, 0, &report));

    CHECK(parse(two_sticks, sizeof(two_sticks), &layout));
    for (uint8_t hat = 0; hat < 16; hat++) {
        uint8_t data[] = {0, 0, 0, 0, 0, 0, 0, 0, hat, 0x80};
        CHECK(decode(&layout, data, sizeof(data), &report));
        CHECK_EQ(report.directions, hat == 0 ? 0 : expected[hat - 1]);
        CHECK_EQ(report.buttons, 1u << 7);
    }
}

static void test_signed_axes_use_the_first_stick(void) {
    hid_gamepad_layout_t layout;
    hid_gamepad_sample_t report;
    CHECK(parse(two_sticks, sizeof(two_sticks), &layout));
    CHECK(decode(&layout, (uint8_t[]){0x00, 0x80, 0xff, 0x7f, 0xff, 0x7f, 0x00, 0x80, 0, 0}, 10, &report));
    CHECK_EQ(report.x, -HID_GAMEPAD_AXIS_ONE);
    CHECK_EQ(report.y, HID_GAMEPAD_AXIS_ONE);
    CHECK(decode(&layout, (uint8_t[]){0x00, 0x40, 0x00, 0x00, 0, 0, 0, 0, 0, 0}, 10, &report));
    CHECK_EQ(report.x, HID_GAMEPAD_AXIS_ONE / 2);
    CHECK_EQ(report.y, 0);
}

static void test_dpad_buttons(void) {
    static const uint16_t expected[] = {PAD_UP, PAD_DOWN, PAD_RIGHT, PAD_LEFT};
    hid_gamepad_layout_t layout;
    hid_gamepad_sample_t report;
    CHECK(parse(dpad_buttons, sizeof(dpad_buttons), &layout));
    for (int i = 0; i < 4; i++) {
        CHECK(decode(&layout, (uint8_t[]){(uint8_t)(0x10 | 1 << i)}, 1, &report));
        CHECK_EQ(report.directions, expected[i]);
        CHECK_EQ(report.buttons, 1);
    }
}

// 255 written in one byte reads as -1.
static void test_short_logical_maximum(void) {
    uint8_t desc[sizeof(with_hat) - 1];
    hid_gamepad_layout_t layout;
    memcpy(desc, with_hat, 18); // up to the three-byte logical maximum
    desc[18] = 0x25;
    desc[19] = 0xff;
    memcpy(&desc[20], &with_hat[21], sizeof(with_hat) - 21);
    CHECK(parse(desc, sizeof(desc), &layout));
    CHECK_EQ(layout.x.max, 255);
}

static void test_rejects_other_devices(void) {
    uint8_t desc[sizeof(with_hat)];
    hid_gamepad_layout_t layout;
    memcpy(desc, with_hat, sizeof(desc));
    desc[3] = 0x02; // mouse
    CHECK(!parse(desc, sizeof(desc), &layout));
    desc[3] = 0x06; // keyboard
    CHECK(!parse(desc, sizeof(desc), &layout));
    CHECK(!parse(dpad_buttons, 20, &layout)); // directions but no buttons
    CHECK(!hid_gamepad_layout_parse(NULL, 0, &layout));
}

static void test_damaged_descriptors(void) {
    const uint8_t *const sources[] = {dragonrise, with_hat, two_sticks, dpad_buttons};
    const uint16_t sizes[] = {sizeof(dragonrise), sizeof(with_hat), sizeof(two_sticks),
                              sizeof(dpad_buttons)};
    hid_gamepad_layout_t layout;
    hid_gamepad_sample_t decoded;

    srand(1);
    // The sanitizers fail the test on any bad access or overflow.
    for (int round = 0; round < 80000; round++) {
        uint8_t desc[sizeof(dragonrise)];
        uint8_t report[12];
        int source = round % 4;
        memcpy(desc, sources[source], sizes[source]);
        for (int i = rand() % 4; i > 0; i--) {
            desc[rand() % sizes[source]] = (uint8_t)rand();
        }
        for (size_t i = 0; i < sizeof(report); i++) {
            report[i] = (uint8_t)rand();
        }
        if (parse(desc, sizes[source], &layout)
            && decode(&layout, report, (uint16_t)(rand() % 13), &decoded)) {
            CHECK(abs(decoded.x) <= HID_GAMEPAD_AXIS_ONE);
            CHECK(abs(decoded.y) <= HID_GAMEPAD_AXIS_ONE);
        }
    }
}

int main(void) {
    test_repeated_x_axis();
    test_hat_directions();
    test_signed_axes_use_the_first_stick();
    test_dpad_buttons();
    test_short_logical_maximum();
    test_rejects_other_devices();
    test_damaged_descriptors();
    return CHECK_RESULT();
}
