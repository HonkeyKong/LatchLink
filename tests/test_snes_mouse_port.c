// Models the console's side of the wire: latch pulses, then reads that sample
// the data line and clock it on the way out.
#include "check.h"
#include "snes_mouse_port.h"

typedef struct {
    snes_mouse_port_t port;
    input_mouse_t mouse;
} rig_t;

static void rig_init(rig_t *rig) {
    input_mouse_config_t config = input_mouse_default_config();
    input_mouse_init(&rig->mouse, &config);
    snes_mouse_port_init(&rig->port);
}

static void latch(rig_t *rig) {
    snes_mouse_port_latch_rise(&rig->port, &rig->mouse);
    snes_mouse_port_latch_fall(&rig->port, &rig->mouse);
}

static bool read_bit(rig_t *rig) {
    bool bit = snes_mouse_port_output(&rig->port);
    snes_mouse_port_clock(&rig->port);
    return bit;
}

static uint32_t read_bits(rig_t *rig, int count) {
    uint32_t value = 0;
    for (int i = 0; i < count; i++) {
        value = (value << 1) | read_bit(rig);
    }
    return value;
}

static uint32_t read_report(rig_t *rig) {
    latch(rig);
    return read_bits(rig, 32);
}

// The strobe sequence from the NESdev wiki: latch high, one read, latch low.
static void cycle_sensitivity(rig_t *rig) {
    snes_mouse_port_latch_rise(&rig->port, &rig->mouse);
    snes_mouse_port_clock(&rig->port);
    snes_mouse_port_latch_fall(&rig->port, &rig->mouse);
}

static void test_exact_stream_msb_first(void) {
    rig_t rig;
    rig_init(&rig);
    input_mouse_set_buttons(&rig.mouse, INPUT_BUTTON_LEFT);
    input_mouse_add_motion(&rig.mouse, 0x35, -0x2A);
    latch(&rig);

    static const char expected[] =
        "00000000" "01000001" "10101010" "00110101";
    for (int i = 0; i < 32; i++) {
        CHECK_EQ(read_bit(&rig), expected[i] == '1');
    }
}

static void test_bits_after_report_read_one(void) {
    rig_t rig;
    rig_init(&rig);
    latch(&rig);
    read_bits(&rig, 32);
    for (int i = 0; i < 300; i++) {
        CHECK_EQ(read_bit(&rig), 1);
    }
}

static void test_line_is_zero_while_latched(void) {
    rig_t rig;
    rig_init(&rig);
    latch(&rig);
    read_bits(&rig, 32);
    CHECK_EQ(snes_mouse_port_output(&rig.port), 1);

    snes_mouse_port_latch_rise(&rig.port, &rig.mouse);
    CHECK_EQ(snes_mouse_port_output(&rig.port), 0);
}

static void test_input_during_read_cannot_tear_report(void) {
    rig_t rig;
    rig_init(&rig);
    input_mouse_add_motion(&rig.mouse, 0x11, 0x22);
    latch(&rig);

    uint32_t value = 0;
    for (int i = 0; i < 32; i++) {
        value = (value << 1) | read_bit(&rig);
        input_mouse_add_motion(&rig.mouse, 1, -1);
        input_mouse_set_buttons(&rig.mouse, i % 2 ? INPUT_BUTTON_RIGHT : INPUT_BUTTON_LEFT);
    }
    CHECK_EQ(value, 0x00012211);

    // Everything that arrived mid-read lands in the next report: 32 counts each way.
    CHECK_EQ(read_report(&rig) & 0xFFFF, 0xA020);
}

static void test_completed_read_consumes_motion(void) {
    rig_t rig;
    rig_init(&rig);
    input_mouse_add_motion(&rig.mouse, 9, 9);
    CHECK_EQ(read_report(&rig) & 0xFFFF, 0x0909);
    CHECK_EQ(read_report(&rig) & 0xFFFF, 0x0000);
}

static void test_unread_axes_are_restored(void) {
    // A read that stops before Y completes loses neither axis.
    rig_t rig;
    rig_init(&rig);
    input_mouse_add_motion(&rig.mouse, 3, 4);
    latch(&rig);
    read_bits(&rig, 23);
    CHECK_EQ(read_report(&rig) & 0xFFFF, 0x0403);

    // Y delivered at 24 clocks; X still pending.
    rig_init(&rig);
    input_mouse_add_motion(&rig.mouse, 3, 4);
    latch(&rig);
    read_bits(&rig, 24);
    CHECK_EQ(read_report(&rig) & 0xFFFF, 0x0003);

    // One short of the end leaves X for the next report.
    rig_init(&rig);
    input_mouse_add_motion(&rig.mouse, 3, 4);
    latch(&rig);
    read_bits(&rig, 31);
    CHECK_EQ(read_report(&rig) & 0xFFFF, 0x0003);

    // A full read leaves nothing, and neither does an over-read.
    rig_init(&rig);
    input_mouse_add_motion(&rig.mouse, 3, 4);
    latch(&rig);
    read_bits(&rig, 40);
    CHECK_EQ(read_report(&rig) & 0xFFFF, 0x0000);
}

static void test_restored_motion_merges_with_new_motion(void) {
    rig_t rig;
    rig_init(&rig);
    input_mouse_add_motion(&rig.mouse, 3, 4);
    latch(&rig);
    input_mouse_add_motion(&rig.mouse, 10, 20);
    CHECK_EQ(read_report(&rig) & 0xFFFF, 0x180D);
}

static void test_restore_can_be_disabled(void) {
    rig_t rig;
    rig_init(&rig);
    rig.port.restore_unread_motion = false;
    input_mouse_add_motion(&rig.mouse, 3, 4);
    latch(&rig);
    read_bits(&rig, 8);
    CHECK_EQ(read_report(&rig) & 0xFFFF, 0x0000);
}

static void test_short_press_restored_if_buttons_unread(void) {
    rig_t rig;
    rig_init(&rig);
    input_mouse_set_buttons(&rig.mouse, INPUT_BUTTON_LEFT);
    input_mouse_set_buttons(&rig.mouse, 0);
    latch(&rig);
    read_bits(&rig, 15);
    CHECK_EQ((read_report(&rig) >> 16) & 0xFF, 0x41);
    CHECK_EQ((read_report(&rig) >> 16) & 0xFF, 0x01);
}

static void test_sensitivity_cycle(void) {
    rig_t rig;
    rig_init(&rig);
    CHECK_EQ((read_report(&rig) >> 16) & 0xFF, 0x01);

    cycle_sensitivity(&rig);
    CHECK_EQ((read_bits(&rig, 32) >> 16) & 0xFF, 0x11);
    CHECK_EQ((read_report(&rig) >> 16) & 0xFF, 0x11);

    cycle_sensitivity(&rig);
    CHECK_EQ((read_bits(&rig, 32) >> 16) & 0xFF, 0x21);

    // Three states, then back to zero.
    cycle_sensitivity(&rig);
    CHECK_EQ((read_bits(&rig, 32) >> 16) & 0xFF, 0x01);
}

static void test_clock_during_latch_does_not_shift(void) {
    rig_t rig;
    rig_init(&rig);
    input_mouse_add_motion(&rig.mouse, 1, 2);
    snes_mouse_port_latch_rise(&rig.port, &rig.mouse);
    for (int i = 0; i < 4; i++) {
        snes_mouse_port_clock(&rig.port);
    }
    snes_mouse_port_latch_fall(&rig.port, &rig.mouse);

    // Four clocks is one extra cycle past wrap; the stream still starts at bit 0.
    CHECK_EQ(read_bits(&rig, 32), 0x00110201);
}

static void test_sensitivity_changes_motion_curve(void) {
    rig_t rig;
    rig_init(&rig);
    cycle_sensitivity(&rig);
    read_bits(&rig, 32);
    input_mouse_add_motion(&rig.mouse, 5, 7);
    CHECK_EQ(read_report(&rig), 0x0011150A);
}

static void test_sign_repeats_across_reads(void) {
    rig_t rig;
    rig_init(&rig);
    input_mouse_add_motion(&rig.mouse, -1, -1);
    CHECK_EQ(read_report(&rig), 0x00018181);
    CHECK_EQ(read_report(&rig), 0x00018080);
}

int main(void) {
    test_exact_stream_msb_first();
    test_bits_after_report_read_one();
    test_line_is_zero_while_latched();
    test_input_during_read_cannot_tear_report();
    test_completed_read_consumes_motion();
    test_unread_axes_are_restored();
    test_restored_motion_merges_with_new_motion();
    test_restore_can_be_disabled();
    test_short_press_restored_if_buttons_unread();
    test_sensitivity_cycle();
    test_clock_during_latch_does_not_shift();
    test_sensitivity_changes_motion_curve();
    test_sign_repeats_across_reads();
    return CHECK_RESULT();
}
