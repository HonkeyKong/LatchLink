// NES Arkanoid "Vaus" paddle on the console's latch and clock lines. Platform
// independent, like snes_mouse_port.h.
//
// D4 carries the knob position: 9 bits, MSB first, inverted. D3 is the fire
// button, which doesn't shift. https://www.nesdev.org/wiki/Arkanoid_controller
//
// The real paddle starts a conversion of several milliseconds at latch and
// meanwhile returns the previous result. Here the current position is loaded at
// once, which is a frame fresher and can't be corrupted by latching too often.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "console_port.h"
#include "input_state.h"

// Travel in 9-bit steps. Arkanoid reads the upper 8 bits, and $62-$F2 is the
// whole playfield. Going further right only adds dead travel. Values below $52
// wrap in the game's own arithmetic and throw the Vaus to the right edge.
#define VAUS_POSITION_MIN (0x62 << 1)
#define VAUS_POSITION_MAX (0xF2 << 1)

typedef struct {
    uint32_t shift;   // the MSB is the bit currently on D4
    int32_t position; // increases to the right
    bool fire;
    bool read;        // clocked since the last sample
    uint8_t pressed;  // short presses in the last sample
} vaus_port_t;

void vaus_port_init(vaus_port_t *vaus);

// Both run on the rising edge of latch, because the game can read the first bit
// a few CPU cycles after latch falls. For the same reason, don't wait for the
// lock: skip vaus_port_sample() if it is taken. The report then repeats the
// previous state, and the input stays pending for the next one.
//
// vaus_port_sample() turns the pending X motion into a new position. Any button
// fires. `mouse` is shared with the input side; the caller must hold its lock.
void vaus_port_sample(vaus_port_t *vaus, input_mouse_t *mouse);
void vaus_port_latch_rise(vaus_port_t *vaus);

// Call on the rising edge of clock, the end of a console read. The ninth bit
// repeats from then on.
CONSOLE_PORT_INLINE void vaus_port_clock(vaus_port_t *vaus) {
    vaus->shift = (vaus->shift << 1) | (vaus->shift & 1);
    vaus->read = true;
}

CONSOLE_PORT_INLINE bool vaus_port_knob(const vaus_port_t *vaus) {
    return (vaus->shift >> 31) != 0;
}

CONSOLE_PORT_INLINE bool vaus_port_fire(const vaus_port_t *vaus) {
    return vaus->fire;
}
