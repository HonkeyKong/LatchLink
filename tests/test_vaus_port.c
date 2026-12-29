// Models the console's side of the wire, see test_snes_mouse_port.c.
#include "check.h"
#include "vaus_port.h"

typedef struct {
    vaus_port_t port;
    input_mouse_t mouse;
} rig_t;

static void rig_init(rig_t *rig) {
    input_mouse_config_t config = input_mouse_default_config();
    config.max_pending = 1023;
    input_mouse_init(&rig->mouse, &config);
    vaus_port_init(&rig->port);
}

static void latch(rig_t *rig) {
    vaus_port_sample(&rig->port, &rig->mouse);
    vaus_port_latch_rise(&rig->port);
}

static bool read_knob(rig_t *rig) {
    bool bit = vaus_port_knob(&rig->port);
    vaus_port_clock(&rig->port);
    return bit;
}

// Eight reads after a latch with the inversion undone, as Arkanoid does it.
static int read_position(rig_t *rig) {
    int value = 0;
    latch(rig);
    for (int i = 0; i < 8; i++) {
        value = value << 1 | !read_knob(rig);
    }
    return value;
}

static void move(rig_t *rig, int32_t dx) {
    input_mouse_add_motion(&rig->mouse, dx, 0);
}

static void test_exact_stream(void) {
    rig_t rig;
    rig_init(&rig);
    // Centered is $AA, or 101010100 with the ninth bit; one step right sets it.
    move(&rig, 1);
    latch(&rig);
    static const char odd[] = "010101010" "0000";
    for (int i = 0; odd[i] != '\0'; i++) {
        CHECK_EQ(read_knob(&rig), odd[i] == '1');
    }

    move(&rig, 1);
    latch(&rig);
    static const char even[] = "010101001" "1111";
    for (int i = 0; even[i] != '\0'; i++) {
        CHECK_EQ(read_knob(&rig), even[i] == '1');
    }
}

static void test_ninth_bit_repeats(void) {
    for (int step = 0; step < 2; step++) {
        rig_t rig;
        rig_init(&rig);
        move(&rig, step);
        read_position(&rig);
        for (int i = 0; i < 300; i++) {
            CHECK_EQ(read_knob(&rig), step == 0);
        }
    }
}

static void test_travel_and_direction(void) {
    rig_t rig;
    rig_init(&rig);
    CHECK_EQ(read_position(&rig), 0xAA);
    move(&rig, 20);
    CHECK_EQ(read_position(&rig), 0xB4);
    move(&rig, -40);
    CHECK_EQ(read_position(&rig), 0xA0);
    CHECK_EQ(read_position(&rig), 0xA0);

    // Overshoot is dropped, so reversing responds at once.
    move(&rig, 1000);
    CHECK_EQ(read_position(&rig), 0xF2);
    CHECK_EQ(read_position(&rig), 0xF2);
    move(&rig, -2);
    CHECK_EQ(read_position(&rig), 0xF1);
    move(&rig, -1000);
    CHECK_EQ(read_position(&rig), 0x62);
    move(&rig, 2);
    CHECK_EQ(read_position(&rig), 0x63);
}

static void test_vertical_motion_is_ignored(void) {
    rig_t rig;
    rig_init(&rig);
    input_mouse_add_motion(&rig.mouse, 0, 100);
    CHECK_EQ(read_position(&rig), 0xAA);

    // It is discarded, not saved up for a later axis swap.
    rig.mouse.config.swap_xy = true;
    CHECK_EQ(read_position(&rig), 0xAA);
    input_mouse_add_motion(&rig.mouse, 0, 10);
    CHECK_EQ(read_position(&rig), 0xAF);
}

static void test_slow_motion_accumulates(void) {
    rig_t rig;
    rig_init(&rig);
    rig.mouse.config.scale_q8 = INPUT_ONE / 4;
    int position = 0;
    for (int i = 0; i < 40; i++) {
        move(&rig, 1);
        position = read_position(&rig);
    }
    CHECK_EQ(position, 0xAA + 5);
}

static void test_input_during_read_cannot_tear_report(void) {
    rig_t rig;
    rig_init(&rig);
    int value = 0;
    latch(&rig);
    for (int i = 0; i < 8; i++) {
        value = value << 1 | !read_knob(&rig);
        move(&rig, 2);
        input_mouse_set_buttons(&rig.mouse, INPUT_BUTTON_LEFT);
        CHECK(!vaus_port_fire(&rig.port));
    }
    CHECK_EQ(value, 0xAA);
    CHECK_EQ(read_position(&rig), 0xB2);
    CHECK(vaus_port_fire(&rig.port));
}

// Two latches without a read, e.g. while a game reads only controller 1.
static void test_unread_latch_loses_nothing(void) {
    rig_t rig;
    rig_init(&rig);
    move(&rig, 10);
    input_mouse_set_buttons(&rig.mouse, INPUT_BUTTON_LEFT);
    input_mouse_set_buttons(&rig.mouse, 0);
    latch(&rig);
    CHECK_EQ(read_position(&rig), 0xAF);
    CHECK(vaus_port_fire(&rig.port));
    CHECK_EQ(read_position(&rig), 0xAF);
    CHECK(!vaus_port_fire(&rig.port));
}

// A latch that finds the lock taken.
static void test_latch_without_sample_defers_input(void) {
    rig_t rig;
    rig_init(&rig);
    CHECK_EQ(read_position(&rig), 0xAA);
    move(&rig, 10);
    input_mouse_set_buttons(&rig.mouse, INPUT_BUTTON_LEFT);
    input_mouse_set_buttons(&rig.mouse, 0);

    vaus_port_latch_rise(&rig.port);
    int value = 0;
    for (int i = 0; i < 8; i++) {
        value = value << 1 | !read_knob(&rig);
    }
    CHECK_EQ(value, 0xAA);
    CHECK(!vaus_port_fire(&rig.port));

    CHECK_EQ(read_position(&rig), 0xAF);
    CHECK(vaus_port_fire(&rig.port));
}

static void test_either_button_fires(void) {
    static const uint8_t buttons[] = {
        INPUT_BUTTON_LEFT, INPUT_BUTTON_RIGHT, INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT,
    };
    for (size_t i = 0; i < sizeof(buttons); i++) {
        rig_t rig;
        rig_init(&rig);
        input_mouse_set_buttons(&rig.mouse, buttons[i]);
        read_position(&rig);
        CHECK(vaus_port_fire(&rig.port));
        read_position(&rig);
        CHECK(vaus_port_fire(&rig.port)); // held
        input_mouse_set_buttons(&rig.mouse, 0);
        read_position(&rig);
        CHECK(!vaus_port_fire(&rig.port));
    }
}

static void test_position_survives_disconnect(void) {
    rig_t rig;
    rig_init(&rig);
    move(&rig, 20);
    read_position(&rig);
    input_mouse_clear(&rig.mouse);
    CHECK_EQ(read_position(&rig), 0xB4);
}

int main(void) {
    test_exact_stream();
    test_ninth_bit_repeats();
    test_travel_and_direction();
    test_vertical_motion_is_ignored();
    test_slow_motion_accumulates();
    test_input_during_read_cannot_tear_report();
    test_unread_latch_loses_nothing();
    test_latch_without_sample_defers_input();
    test_either_button_fires();
    test_position_survives_disconnect();
    return CHECK_RESULT();
}
