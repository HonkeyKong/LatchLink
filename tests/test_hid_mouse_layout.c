#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "hid_mouse_layout.h"

// The example mouse from the HID specification, appendix E.10.
static const uint8_t plain[] = {
    0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0x09, 0x01, 0xa1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x03,
    0x15, 0x00, 0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05, 0x81, 0x01,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x15, 0x81, 0x25, 0x7f, 0x75, 0x08, 0x95, 0x02, 0x81, 0x06,
    0xc0, 0xc0,
};

// 8BitDo Retro R8 receiver: report ID 1, 16-bit axes.
static const uint8_t bitdo_r8[] = {
    0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0x85, 0x01, 0x09, 0x01, 0xa1, 0x00, 0x05, 0x09, 0x19, 0x01,
    0x29, 0x05, 0x15, 0x00, 0x25, 0x01, 0x95, 0x05, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x03,
    0x81, 0x01, 0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x16, 0x01, 0x80, 0x26, 0xff, 0x7f, 0x75, 0x10,
    0x95, 0x02, 0x81, 0x06, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7f, 0x75, 0x08, 0x95, 0x01, 0x81, 0x06,
    0x05, 0x0c, 0x0a, 0x38, 0x02, 0x15, 0x81, 0x25, 0x7f, 0x75, 0x08, 0x95, 0x01, 0x81, 0x06, 0xc0,
    0xc0,
};

// Logitech ERGO M575 trackball: report ID 2, 16 buttons, 12-bit axes, and a
// vendor collection after the mouse.
static const uint8_t logitech_m575[] = {
    0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0x85, 0x02, 0x09, 0x01, 0xa1, 0x00, 0x95, 0x10, 0x75, 0x01,
    0x15, 0x00, 0x25, 0x01, 0x05, 0x09, 0x19, 0x01, 0x29, 0x10, 0x81, 0x02, 0x05, 0x01, 0x16, 0x01,
    0xf8, 0x26, 0xff, 0x07, 0x75, 0x0c, 0x95, 0x02, 0x09, 0x30, 0x09, 0x31, 0x81, 0x06, 0x15, 0x81,
    0x25, 0x7f, 0x75, 0x08, 0x95, 0x01, 0x09, 0x38, 0x81, 0x06, 0x95, 0x01, 0x05, 0x0c, 0x0a, 0x38,
    0x02, 0x81, 0x06, 0xc0, 0xc0, 0x06, 0x43, 0xff, 0x0a, 0x02, 0x02, 0xa1, 0x01, 0x85, 0x11, 0x75,
    0x08, 0x95, 0x13, 0x15, 0x00, 0x26, 0xff, 0x00, 0x09, 0x02, 0x81, 0x00, 0x09, 0x02, 0x91, 0x00,
    0xc0,
};

// Decodes from an exact-size heap block so the sanitizer sees any overread.
static bool decode(const hid_mouse_layout_t *layout, const uint8_t *data, uint16_t len,
                   hid_mouse_sample_t *out) {
    uint8_t *exact = malloc(len != 0 ? len : 1);
    memcpy(exact, data, len);
    bool ok = hid_mouse_layout_decode(layout, exact, len, out);
    free(exact);
    return ok;
}

static bool parse(const uint8_t *desc, uint16_t len, hid_mouse_layout_t *out) {
    uint8_t *exact = malloc(len != 0 ? len : 1);
    memcpy(exact, desc, len);
    bool ok = hid_mouse_layout_parse(exact, len, out);
    free(exact);
    return ok;
}

static void test_plain(void) {
    hid_mouse_layout_t layout;
    hid_mouse_sample_t report;
    CHECK(parse(plain, sizeof(plain), &layout));
    CHECK_EQ(layout.report_id, 0);
    CHECK(decode(&layout, (uint8_t[]){0x02, 0xfb, 0x07}, 3, &report));
    CHECK(!report.left);
    CHECK(report.right);
    CHECK_EQ(report.dx, -5);
    CHECK_EQ(report.dy, 7);
    CHECK(decode(&layout, (uint8_t[]){0x01, 0x80, 0x7f, 0x55}, 4, &report)); // extra byte
    CHECK(report.left);
    CHECK_EQ(report.dx, -128);
    CHECK_EQ(report.dy, 127);
    CHECK(!decode(&layout, (uint8_t[]){0x01, 0x05}, 2, &report));
    CHECK(!decode(&layout, (uint8_t[]){0}, 0, &report));
}

// The trackball failure: read as a plain report, ID 1 held the left button,
// buttons moved the pointer right and X became Y.
static void test_report_id_is_not_a_button(void) {
    uint8_t desc[sizeof(plain) + 2];
    hid_mouse_layout_t layout;
    hid_mouse_sample_t report;
    memcpy(desc, plain, 6);
    memcpy(&desc[6], (uint8_t[]){0x85, 0x01}, 2);
    memcpy(&desc[8], &plain[6], sizeof(plain) - 6);
    CHECK(parse(desc, sizeof(desc), &layout));
    CHECK_EQ(layout.report_id, 1);

    CHECK(decode(&layout, (uint8_t[]){0x01, 0x00, 0x09, 0xfd}, 4, &report));
    CHECK(!report.left);
    CHECK_EQ(report.dx, 9);
    CHECK_EQ(report.dy, -3);
    CHECK(decode(&layout, (uint8_t[]){0x01, 0x06, 0x00, 0x00}, 4, &report)); // right + middle
    CHECK(!report.left);
    CHECK(report.right);
    CHECK_EQ(report.dx, 0);
    CHECK(!decode(&layout, (uint8_t[]){0x02, 0x01, 0x05, 0x05}, 4, &report)); // another report
}

static void test_real_devices(void) {
    hid_mouse_layout_t layout;
    hid_mouse_sample_t report;
    CHECK(parse(bitdo_r8, sizeof(bitdo_r8), &layout));
    CHECK(decode(&layout, (uint8_t[]){0x01, 0x01, 0x2c, 0x01, 0xd4, 0xfe, 0x00, 0x00}, 8, &report));
    CHECK(report.left);
    CHECK_EQ(report.dx, 300);
    CHECK_EQ(report.dy, -300);

    CHECK(parse(logitech_m575, sizeof(logitech_m575), &layout));
    CHECK_EQ(layout.report_id, 2);
    // X = -2 (0xffe), Y = 0x123, packed into three bytes.
    CHECK(decode(&layout, (uint8_t[]){0x02, 0x02, 0x00, 0xfe, 0x3f, 0x12, 0x00, 0x00}, 8, &report));
    CHECK(!report.left);
    CHECK(report.right);
    CHECK_EQ(report.dx, -2);
    CHECK_EQ(report.dy, 0x123);
}

static void test_rejects_other_devices(void) {
    uint8_t desc[sizeof(plain)];
    hid_mouse_layout_t layout;

    memcpy(desc, plain, sizeof(plain));
    desc[3] = 0x06; // keyboard
    CHECK(!parse(desc, sizeof(desc), &layout));
    memcpy(desc, plain, sizeof(plain));
    desc[47] = 0x02; // absolute axes, like a tablet
    CHECK(!parse(desc, sizeof(desc), &layout));
    CHECK(!hid_mouse_layout_parse(NULL, 0, &layout)); // TinyUSB passes this for an oversized descriptor
}

static void test_damaged_descriptors(void) {
    static const uint8_t huge[] = {
        0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0x77, 0xff, 0xff, 0xff, 0xff,
        0x97, 0xff, 0xff, 0xff, 0xff, 0x09, 0x30, 0x81, 0x06, 0xc0,
    };
    const uint8_t *const sources[] = {plain, bitdo_r8, logitech_m575};
    const uint16_t sizes[] = {sizeof(plain), sizeof(bitdo_r8), sizeof(logitech_m575)};
    static const uint8_t report[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    hid_mouse_layout_t layout;
    hid_mouse_sample_t decoded;

    CHECK(!parse(huge, sizeof(huge), &layout));
    srand(1);
    // No outcome to check: the sanitizers fail the test on any bad access.
    for (int round = 0; round < 60000; round++) {
        uint8_t desc[sizeof(logitech_m575)];
        int source = round % 3;
        uint16_t len = (uint16_t)(rand() % (sizes[source] + 1));
        memcpy(desc, sources[source], sizes[source]);
        for (int i = rand() % 4; i > 0; i--) {
            desc[rand() % sizes[source]] = (uint8_t)rand();
        }
        if (round & 1) {
            len = sizes[source];
        }
        if (parse(desc, len, &layout)) {
            decode(&layout, report, (uint16_t)(rand() % 9), &decoded);
        }
    }
}

int main(void) {
    test_plain();
    test_report_id_is_not_a_button();
    test_real_devices();
    test_rejects_other_devices();
    test_damaged_descriptors();
    return CHECK_RESULT();
}
