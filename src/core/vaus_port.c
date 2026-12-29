#include "vaus_port.h"

#include <string.h>

#include "console_ram.h"

#define POSITION_BITS 9
#define POSITION_MASK ((1u << POSITION_BITS) - 1)
#define FILL_BITS (32 - POSITION_BITS)

static uint32_t CONSOLE_RAM_FUNC(build_report)(int32_t position) {
    uint32_t bits = ~(uint32_t)position & POSITION_MASK;
    uint32_t fill = (bits & 1) ? (1u << FILL_BITS) - 1 : 0;
    return bits << FILL_BITS | fill;
}

void vaus_port_init(vaus_port_t *vaus) {
    memset(vaus, 0, sizeof(*vaus));
    vaus->position = (VAUS_POSITION_MIN + VAUS_POSITION_MAX) / 2;
    vaus->shift = build_report(vaus->position);
}

void CONSOLE_RAM_FUNC(vaus_port_sample)(vaus_port_t *vaus, input_mouse_t *mouse) {
    if (!vaus->read) {
        input_mouse_restore(mouse, 0, 0, vaus->pressed);
    }

    // Take everything, so motion past the end of travel is dropped, not queued.
    // Y is discarded.
    input_mouse_sample_t sample = input_mouse_take(mouse, INT32_MAX);
    int32_t position = vaus->position + sample.dx;
    if (position < VAUS_POSITION_MIN) {
        position = VAUS_POSITION_MIN;
    } else if (position > VAUS_POSITION_MAX) {
        position = VAUS_POSITION_MAX;
    }

    vaus->position = position;
    vaus->fire = sample.buttons != 0;
    vaus->pressed = sample.pressed;
    vaus->read = false;
}

void CONSOLE_RAM_FUNC(vaus_port_latch_rise)(vaus_port_t *vaus) {
    vaus->shift = build_report(vaus->position);
}
