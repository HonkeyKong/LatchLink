#include "check.h"
#include "snes_mouse_report.h"

static uint32_t build(int32_t dx, int32_t dy, bool left, bool right, uint8_t sensitivity) {
    snes_mouse_signs_t signs = {0, 0};
    snes_mouse_fields_t fields = {dx, dy, left, right, sensitivity, true};
    return snes_mouse_build_report(&fields, &signs);
}

static void test_layout(void) {
    CHECK_EQ(build(0, 0, false, false, 0), 0x00010000);
    CHECK_EQ(build(0, 0, true, false, 0), 0x00410000);
    CHECK_EQ(build(0, 0, false, true, 0), 0x00810000);
    CHECK_EQ(build(0, 0, true, true, 0), 0x00C10000);
    CHECK_EQ(build(0, 0, false, false, 1), 0x00110000);
    CHECK_EQ(build(0, 0, false, false, 2), 0x00210000);
}

static void test_axes(void) {
    // Y is the third byte, X the fourth.
    CHECK_EQ(build(1, 0, false, false, 0), 0x00010001);
    CHECK_EQ(build(-1, 0, false, false, 0), 0x00010081);
    CHECK_EQ(build(0, 1, false, false, 0), 0x00010100);
    CHECK_EQ(build(0, -1, false, false, 0), 0x00018100);
    CHECK_EQ(build(127, 127, false, false, 0), 0x00017F7F);
    CHECK_EQ(build(-127, -127, false, false, 0), 0x0001FFFF);
    CHECK_EQ(build(5, -5, true, true, 0), 0x00C18505);
}

static void test_clamping(void) {
    CHECK_EQ(build(128, -128, false, false, 0), 0x0001FF7F);
    CHECK_EQ(build(100000, -100000, false, false, 0), 0x0001FF7F);
    CHECK_EQ(build(INT32_MAX, INT32_MIN, false, false, 0), 0x0001FF7F);
}

static void test_zero_motion_repeats_last_sign(void) {
    snes_mouse_signs_t signs = {0, 0};
    snes_mouse_fields_t fields = {-3, -4, false, false, 0, true};
    CHECK_EQ(snes_mouse_build_report(&fields, &signs), 0x00018483);

    fields.dx = 0;
    fields.dy = 0;
    CHECK_EQ(snes_mouse_build_report(&fields, &signs), 0x00018080);

    fields.dx = 2;
    CHECK_EQ(snes_mouse_build_report(&fields, &signs), 0x00018002);

    fields.dx = 0;
    CHECK_EQ(snes_mouse_build_report(&fields, &signs), 0x00018000);
}

static void test_sensitivity_curve(void) {
    static const uint8_t expected[3][10] = {
        {0, 1, 2, 3, 4, 5, 6, 7, 8, 9},
        {0, 1, 2, 3, 8, 10, 12, 21, 21, 21},
        {0, 1, 4, 9, 12, 20, 24, 28, 28, 28},
    };
    for (uint8_t sensitivity = 0; sensitivity < 3; sensitivity++) {
        for (uint8_t value = 0; value < 10; value++) {
            CHECK_EQ(snes_mouse_apply_curve(value, sensitivity), expected[sensitivity][value]);
        }
    }
    CHECK_EQ(snes_mouse_apply_curve(127, 1), 21);
    CHECK_EQ(snes_mouse_apply_curve(127, 2), 28);
    CHECK_EQ(snes_mouse_apply_curve(127, 0), 127);

    // Report fields carry the mapped magnitude with its sign.
    CHECK_EQ(build(-5, 7, false, false, 1), 0x0011158A);
    CHECK_EQ(build(-5, 7, false, false, 2), 0x00211C94);
}

static void test_curve_can_be_bypassed(void) {
    snes_mouse_signs_t signs = {0, 0};
    snes_mouse_fields_t fields = {-5, 7, false, false, 2, false};
    CHECK_EQ(snes_mouse_build_report(&fields, &signs), 0x00210785);
}

int main(void) {
    test_layout();
    test_axes();
    test_clamping();
    test_zero_motion_repeats_last_sign();
    test_sensitivity_curve();
    test_curve_can_be_bypassed();
    return CHECK_RESULT();
}
