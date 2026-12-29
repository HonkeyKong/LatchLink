// SNES mouse behaviour on the console's latch and clock lines. Platform
// independent, driven by edge events from the firmware or a test harness.
//
// The report is built once, on the falling edge of latch, and input arriving
// afterwards only touches the accumulators, so a report cannot tear mid-read.
// Building there is safe for timing because the first eight bits sent are
// always zero, which leaves eight console reads before motion reaches the wire.
#pragma once

#include "console_port.h"
#include "input_state.h"
#include "snes_mouse_report.h"

typedef struct {
    console_port_t port;
    snes_mouse_signs_t signs;
    uint8_t sensitivity;
    bool apply_sensitivity_curve; // false reports the setting but leaves motion linear
    bool restore_unread_motion;   // false consumes motion at latch, like the real mouse

    // What the in-flight report took from the accumulators.
    input_mouse_sample_t in_flight;
} snes_mouse_port_t;

void snes_mouse_port_init(snes_mouse_port_t *mouse_port);

// `mouse` is shared with the input side; the caller must hold its lock.
void snes_mouse_port_latch_rise(snes_mouse_port_t *mouse_port, input_mouse_t *mouse);
void snes_mouse_port_latch_fall(snes_mouse_port_t *mouse_port, input_mouse_t *mouse);

// Call on the rising edge of clock, the end of a console read.
CONSOLE_PORT_INLINE void snes_mouse_port_clock(snes_mouse_port_t *mouse_port) {
    if (mouse_port->port.latched) {
        // The original mouse's sensitivity command.
        uint8_t next = mouse_port->sensitivity + 1;
        mouse_port->sensitivity = next == SNES_MOUSE_SENSITIVITY_COUNT ? 0 : next;
    } else {
        console_port_shift(&mouse_port->port);
    }
}

CONSOLE_PORT_INLINE bool snes_mouse_port_output(const snes_mouse_port_t *mouse_port) {
    return console_port_output(&mouse_port->port);
}
