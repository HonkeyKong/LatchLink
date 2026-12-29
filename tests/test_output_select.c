#include "check.h"
#include "output_select.h"

static output_select_t make_select(void) {
    output_select_t select = {.output = {OUTPUT_VAUS, OUTPUT_SNES_PAD}};
    return select;
}

static void test_follows_the_attached_device(void) {
    output_select_t select = make_select();
    CHECK_EQ(output_select_protocol(&select), OUTPUT_VAUS);
    output_select_attach(&select, INPUT_SOURCE_PAD);
    CHECK_EQ(output_select_protocol(&select), OUTPUT_SNES_PAD);
    output_select_detach(&select, INPUT_SOURCE_PAD);
    CHECK_EQ(output_select_protocol(&select), OUTPUT_SNES_PAD); // nothing better to do
    output_select_attach(&select, INPUT_SOURCE_MOUSE);
    CHECK_EQ(output_select_protocol(&select), OUTPUT_VAUS);

    select.output[INPUT_SOURCE_MOUSE] = OUTPUT_SNES_MOUSE; // settings changed
    CHECK_EQ(output_select_protocol(&select), OUTPUT_SNES_MOUSE);
}

static void test_with_both_attached(void) {
    output_select_t select = make_select();
    output_select_attach(&select, INPUT_SOURCE_MOUSE);
    output_select_attach(&select, INPUT_SOURCE_PAD);
    CHECK_EQ(output_select_protocol(&select), OUTPUT_VAUS); // attaching doesn't interrupt
    output_select_press(&select, INPUT_SOURCE_PAD);
    CHECK_EQ(output_select_protocol(&select), OUTPUT_SNES_PAD);
    output_select_press(&select, INPUT_SOURCE_MOUSE);
    CHECK_EQ(output_select_protocol(&select), OUTPUT_VAUS);
    output_select_detach(&select, INPUT_SOURCE_PAD); // the inactive one
    CHECK_EQ(output_select_protocol(&select), OUTPUT_VAUS);
    output_select_attach(&select, INPUT_SOURCE_PAD);
    output_select_detach(&select, INPUT_SOURCE_MOUSE);
    CHECK_EQ(output_select_protocol(&select), OUTPUT_SNES_PAD);
}

int main(void) {
    test_follows_the_attached_device();
    test_with_both_attached();
    return CHECK_RESULT();
}
