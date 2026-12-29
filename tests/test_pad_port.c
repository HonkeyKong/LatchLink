// Models the console's side of the wire, see test_snes_mouse_port.c.
#include "check.h"
#include "pad_port.h"

static bool read_bit(console_port_t *port, uint16_t held, bool snes) {
    bool bit = console_port_output(port);
    pad_port_clock(port, held, snes);
    return bit;
}

static void check_stream(uint16_t held, bool snes, const char *expected) {
    console_port_t port = {0};
    pad_port_latch_rise(&port, held, snes);
    pad_port_latch_fall(&port);
    for (int i = 0; expected[i] != '\0'; i++) {
        CHECK_EQ(read_bit(&port, held, snes), expected[i] == '1');
    }
    for (int i = 0; i < 300; i++) {
        CHECK(read_bit(&port, held, snes));
    }
}

static void test_nes_order(void) {
    check_stream(0, false, "00000000");
    check_stream(PAD_A, false, "10000000");
    check_stream(PAD_B, false, "01000000");
    check_stream(PAD_SELECT, false, "00100000");
    check_stream(PAD_START, false, "00010000");
    check_stream(PAD_UP, false, "00001000");
    check_stream(PAD_DOWN, false, "00000100");
    check_stream(PAD_LEFT, false, "00000010");
    check_stream(PAD_RIGHT, false, "00000001");
    check_stream(PAD_X | PAD_Y | PAD_L | PAD_R, false, "00000000"); // not on an NES controller
}

static void test_snes_order(void) {
    static const uint16_t order[] = {
        PAD_B, PAD_Y, PAD_SELECT, PAD_START, PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT,
        PAD_A, PAD_X, PAD_L, PAD_R,
    };
    check_stream(0, true, "0000000000000000");
    check_stream(0xfff0, true, "1111111111110000");
    for (int i = 0; i < 12; i++) {
        char expected[] = "0000000000000000";
        expected[i] = '1';
        check_stream(order[i], true, expected);
    }
}

static void test_report_is_fixed_at_latch(void) {
    console_port_t port = {0};
    pad_port_latch_rise(&port, PAD_A, false);
    pad_port_latch_fall(&port);
    CHECK(read_bit(&port, PAD_B | PAD_START, false));
    for (int i = 0; i < 7; i++) {
        CHECK(!read_bit(&port, PAD_B | PAD_START, false));
    }
}

static void test_reads_while_latched_repeat_the_first_button(void) {
    console_port_t port = {0};
    pad_port_latch_rise(&port, PAD_A, false);
    CHECK(read_bit(&port, PAD_A, false));
    CHECK(read_bit(&port, 0, false)); // released; the next read sees it
    CHECK(!read_bit(&port, 0, false));
    pad_port_latch_fall(&port);
    CHECK(!read_bit(&port, 0, false));
}

int main(void) {
    test_nes_order();
    test_snes_order();
    test_report_is_fixed_at_latch();
    test_reads_while_latched_repeat_the_first_button();
    return CHECK_RESULT();
}
