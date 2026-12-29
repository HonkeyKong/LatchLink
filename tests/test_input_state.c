#include "check.h"
#include "input_state.h"

static input_mouse_t make_mouse(void) {
    input_mouse_t mouse;
    input_mouse_config_t config = input_mouse_default_config();
    input_mouse_init(&mouse, &config);
    return mouse;
}

static void test_accumulates_between_takes(void) {
    input_mouse_t mouse = make_mouse();
    input_mouse_add_motion(&mouse, 3, -2);
    input_mouse_add_motion(&mouse, 4, -2);

    input_mouse_sample_t sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, 7);
    CHECK_EQ(sample.dy, -4);

    sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, 0);
    CHECK_EQ(sample.dy, 0);
}

static void test_fractional_scaling_preserves_slow_motion(void) {
    input_mouse_t mouse = make_mouse();
    mouse.config.scale_q8 = INPUT_ONE / 4;

    int32_t total = 0;
    for (int i = 0; i < 40; i++) {
        input_mouse_add_motion(&mouse, 1, 0);
        total += input_mouse_take(&mouse, 127).dx;
    }
    CHECK_EQ(total, 10);
}

static void test_fraction_truncates_toward_zero(void) {
    input_mouse_t mouse = make_mouse();
    mouse.config.scale_q8 = INPUT_ONE / 2;

    input_mouse_add_motion(&mouse, -1, 1);
    input_mouse_sample_t sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, 0);
    CHECK_EQ(sample.dy, 0);

    input_mouse_add_motion(&mouse, -1, 1);
    sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, -1);
    CHECK_EQ(sample.dy, 1);
}

static void test_axis_transforms(void) {
    input_mouse_t mouse = make_mouse();
    mouse.config.invert_x = true;
    input_mouse_add_motion(&mouse, 5, 9);
    input_mouse_sample_t sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, -5);
    CHECK_EQ(sample.dy, 9);

    mouse = make_mouse();
    mouse.config.invert_y = true;
    input_mouse_add_motion(&mouse, 5, 9);
    sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, 5);
    CHECK_EQ(sample.dy, -9);

    // Inversion applies to the axis as it leaves the swap.
    mouse = make_mouse();
    mouse.config.swap_xy = true;
    mouse.config.invert_x = true;
    input_mouse_add_motion(&mouse, 5, 9);
    sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, -9);
    CHECK_EQ(sample.dy, 5);
}

static void test_backlog_is_bounded(void) {
    input_mouse_t mouse = make_mouse();
    for (int i = 0; i < 1000; i++) {
        input_mouse_add_motion(&mouse, 127, -127);
    }
    input_mouse_sample_t sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, 127);
    CHECK_EQ(sample.dy, -127);

    // Default limit is one report, so a spin leaves nothing behind.
    sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, 0);
    CHECK_EQ(sample.dy, 0);
}

static void test_larger_backlog_drains_over_reads(void) {
    input_mouse_t mouse = make_mouse();
    mouse.config.max_pending = 200;
    for (int i = 0; i < 1000; i++) {
        input_mouse_add_motion(&mouse, 127, 0);
    }
    CHECK_EQ(input_mouse_take(&mouse, 127).dx, 127);
    CHECK_EQ(input_mouse_take(&mouse, 127).dx, 73);
    CHECK_EQ(input_mouse_take(&mouse, 127).dx, 0);
}

static void test_extreme_values_do_not_overflow(void) {
    input_mouse_t mouse = make_mouse();
    mouse.config.scale_q8 = INT32_MAX;
    input_mouse_add_motion(&mouse, INT32_MIN, INT32_MAX);
    input_mouse_sample_t sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, -127);
    CHECK_EQ(sample.dy, 127);
}

static void test_buttons_follow_held_state(void) {
    input_mouse_t mouse = make_mouse();
    input_mouse_set_buttons(&mouse, INPUT_BUTTON_LEFT);
    CHECK_EQ(input_mouse_take(&mouse, 127).buttons, INPUT_BUTTON_LEFT);
    CHECK_EQ(input_mouse_take(&mouse, 127).buttons, INPUT_BUTTON_LEFT);

    input_mouse_set_buttons(&mouse, 0);
    CHECK_EQ(input_mouse_take(&mouse, 127).buttons, 0);
}

static void test_short_press_survives_one_read(void) {
    input_mouse_t mouse = make_mouse();
    input_mouse_set_buttons(&mouse, INPUT_BUTTON_RIGHT);
    input_mouse_set_buttons(&mouse, 0);

    input_mouse_sample_t sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.buttons, INPUT_BUTTON_RIGHT);
    CHECK_EQ(sample.pressed, INPUT_BUTTON_RIGHT);
    CHECK_EQ(input_mouse_take(&mouse, 127).buttons, 0);
}

static void test_clear_releases_everything(void) {
    input_mouse_t mouse = make_mouse();
    input_mouse_set_buttons(&mouse, INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT);
    input_mouse_add_motion(&mouse, 50, 50);
    input_mouse_clear(&mouse);

    input_mouse_sample_t sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.buttons, 0);
    CHECK_EQ(sample.dx, 0);
    CHECK_EQ(sample.dy, 0);
}

static void test_restore_respects_limit(void) {
    input_mouse_t mouse = make_mouse();
    input_mouse_add_motion(&mouse, 100, 0);
    input_mouse_restore(&mouse, 100, -3, 0);

    input_mouse_sample_t sample = input_mouse_take(&mouse, 127);
    CHECK_EQ(sample.dx, 127);
    CHECK_EQ(sample.dy, -3);
    CHECK_EQ(input_mouse_take(&mouse, 127).dx, 0);
}

int main(void) {
    test_accumulates_between_takes();
    test_fractional_scaling_preserves_slow_motion();
    test_fraction_truncates_toward_zero();
    test_axis_transforms();
    test_backlog_is_bounded();
    test_larger_backlog_drains_over_reads();
    test_extreme_values_do_not_overflow();
    test_buttons_follow_held_state();
    test_short_press_survives_one_read();
    test_clear_releases_everything();
    test_restore_respects_limit();
    return CHECK_RESULT();
}
