#include "check.h"
#include "usb_gamepad_input.h"

// X, Y, hat, one byte each, then 16 buttons.
static hid_gamepad_layout_t make_layout(void) {
    hid_gamepad_layout_t layout = {
        .x = {{0, 8}, -100, 100}, .y = {{8, 8}, -100, 100}, .hat = {{16, 8}, 0, 7},
    };
    for (uint16_t i = 0; i < 16; i++) {
        layout.buttons[i] = (hid_field_t){(uint16_t)(24 + i), 1};
    }
    return layout;
}

typedef struct {
    usb_gamepad_input_t usb;
    input_pad_t pad;
    input_pad_map_t map;
} rig_t;

static rig_t make_rig(void) {
    rig_t rig = {.map = input_pad_default_map()};
    hid_gamepad_layout_t layout = make_layout();
    CHECK(usb_gamepad_input_mount(&rig.usb, 1, 0, &layout));
    return rig;
}

#define HAT_CENTERED 8

static uint16_t report(rig_t *rig, int8_t x, int8_t y, uint8_t hat, uint16_t buttons) {
    uint8_t data[] = {(uint8_t)x, (uint8_t)y, hat, (uint8_t)buttons, (uint8_t)(buttons >> 8)};
    CHECK(usb_gamepad_input_report(&rig->usb, &rig->map, &rig->pad, 1, 0, data, sizeof(data)));
    return rig->pad.held;
}

static void test_each_button(void) {
    static const struct {
        int button;
        uint16_t expected;
    } cases[] = {
        {1, PAD_Y}, {2, PAD_B}, {3, PAD_A}, {4, PAD_X}, {5, PAD_L}, {6, PAD_R},
        {7, 0}, {8, 0}, {9, PAD_SELECT}, {10, PAD_START}, {11, 0},
    };
    rig_t rig = make_rig();
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        CHECK_EQ(report(&rig, 0, 0, HAT_CENTERED, (uint16_t)(1u << (cases[i].button - 1))),
                 cases[i].expected);
    }
    CHECK_EQ(report(&rig, 0, 0, 0, 0x3ff),
             PAD_Y | PAD_B | PAD_A | PAD_X | PAD_L | PAD_R | PAD_SELECT | PAD_START | PAD_UP);
    CHECK_EQ(report(&rig, 0, 0, HAT_CENTERED, 0), 0);
}

static void test_custom_map(void) {
    rig_t rig = make_rig();
    rig.map = (input_pad_map_t){.source = {[PAD_MAP_B] = 16, [PAD_MAP_L] = 16}};
    CHECK_EQ(report(&rig, 0, 0, HAT_CENTERED, 0x8000), PAD_B | PAD_L);
    CHECK_EQ(report(&rig, 0, 0, HAT_CENTERED, 0x7fff), 0); // unassigned buttons do nothing
    CHECK_EQ(input_pad_apply_map(&(input_pad_map_t){.source = {[PAD_MAP_A] = 32}},
                                 0x80000000u, 0), PAD_A);
}

static void test_stick_threshold_and_hysteresis(void) {
    rig_t rig = make_rig();
    CHECK_EQ(report(&rig, 45, 0, HAT_CENTERED, 0), 0);
    CHECK_EQ(report(&rig, 55, 0, HAT_CENTERED, 0), PAD_RIGHT);
    CHECK_EQ(report(&rig, 45, 0, HAT_CENTERED, 0), PAD_RIGHT);
    CHECK_EQ(report(&rig, 35, 0, HAT_CENTERED, 0), 0);
    CHECK_EQ(report(&rig, 45, 0, HAT_CENTERED, 0), 0);
    CHECK_EQ(report(&rig, 55, 0, HAT_CENTERED, 0), PAD_RIGHT);
    CHECK_EQ(report(&rig, -45, 0, HAT_CENTERED, 0), 0); // the other side starts afresh
    CHECK_EQ(report(&rig, -100, -100, HAT_CENTERED, 0), PAD_LEFT | PAD_UP);
    CHECK_EQ(report(&rig, 0, 100, HAT_CENTERED, 0), PAD_DOWN);
}

static void test_opposite_directions_cancel(void) {
    rig_t rig = make_rig();
    CHECK_EQ(report(&rig, 100, 0, 6, 0), 0);                    // stick right, hat left
    CHECK_EQ(report(&rig, 100, 100, 0, 0), PAD_RIGHT);          // stick down-right, hat up
    CHECK_EQ(report(&rig, 100, 0, 0, 0), PAD_RIGHT | PAD_UP);   // both add up otherwise
}

static void test_ownership_and_disconnect(void) {
    rig_t rig = make_rig();
    hid_gamepad_layout_t layout = make_layout();
    static const uint8_t press[] = {0, 0, HAT_CENTERED, 0xff, 0xff};

    CHECK(!usb_gamepad_input_mount(&rig.usb, 2, 0, &layout));
    CHECK(!usb_gamepad_input_report(&rig.usb, &rig.map, &rig.pad, 2, 0, press, sizeof(press)));
    CHECK(!usb_gamepad_input_report(&rig.usb, &rig.map, &rig.pad, 1, 1, press, sizeof(press)));
    CHECK(!usb_gamepad_input_report(&rig.usb, &rig.map, &rig.pad, 1, 0, press, 4)); // too short
    CHECK_EQ(rig.pad.held, 0);

    CHECK_EQ(report(&rig, 100, 0, HAT_CENTERED, 2), PAD_B | PAD_RIGHT);
    CHECK_EQ(rig.usb.buttons, 2);
    CHECK(!usb_gamepad_input_unmount(&rig.usb, &rig.pad, 2, 0));
    CHECK_EQ(rig.pad.held, PAD_B | PAD_RIGHT);
    CHECK(usb_gamepad_input_unmount(&rig.usb, &rig.pad, 1, 0));
    CHECK_EQ(rig.pad.held, 0);
    CHECK_EQ(rig.usb.buttons, 0);

    CHECK(usb_gamepad_input_mount(&rig.usb, 1, 0, &layout));
    CHECK_EQ(report(&rig, 45, 0, HAT_CENTERED, 0), 0); // no leftover stick state
}

int main(void) {
    test_each_button();
    test_custom_map();
    test_stick_threshold_and_hysteresis();
    test_opposite_directions_cancel();
    test_ownership_and_disconnect();
    return CHECK_RESULT();
}
