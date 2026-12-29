// Standard NES and SNES controllers on the console's latch and clock lines.
// Platform independent, like snes_mouse_port.h.
//
// Both send held buttons as 1, first bit first, and repeat 1 after their 8 or 16
// bits. While latch is high the first button is passed through live.
// https://www.nesdev.org/wiki/Standard_controller
// https://snes.nesdev.org/wiki/Standard_controller
#pragma once

#include "console_port.h"
#include "input_pad.h"

CONSOLE_PORT_INLINE uint32_t pad_port_report(uint16_t held, bool snes) {
    if (snes) {
        // The low four bits of `held` are always 0, the controller's signature.
        return (uint32_t)held << 16 | 0xffff;
    }
    // A, B, then the same six as the SNES controller's.
    uint32_t bits = (held & (PAD_SELECT | PAD_START | PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT))
                  | ((held & PAD_A) ? 0x8000u : 0)
                  | ((held & PAD_B) ? 0x4000u : 0);
    return bits << 16 | 0xffffff;
}

CONSOLE_PORT_INLINE void pad_port_latch_rise(console_port_t *port, uint16_t held, bool snes) {
    port->latched = true;
    port->shift = pad_port_report(held, snes);
}

CONSOLE_PORT_INLINE void pad_port_latch_fall(console_port_t *port) {
    port->latched = false;
}

// Call on the rising edge of clock, the end of a console read.
CONSOLE_PORT_INLINE void pad_port_clock(console_port_t *port, uint16_t held, bool snes) {
    if (port->latched) {
        port->shift = pad_port_report(held, snes);
    } else {
        console_port_shift(port);
    }
}
