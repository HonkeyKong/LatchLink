// Latch/clock shift register shared by console output protocols.
//
// Everything here is forced inline so that the firmware's RAM-resident polling
// loop never takes a flash cache miss on the clock path.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define CONSOLE_PORT_INLINE static inline __attribute__((always_inline))

typedef struct {
    uint32_t shift;  // the MSB is the bit currently on the data line
    uint8_t clocks;  // shifts since the last load, saturating
    bool latched;
} console_port_t;

CONSOLE_PORT_INLINE bool console_port_output(const console_port_t *port) {
    return (port->shift >> 31) != 0;
}

CONSOLE_PORT_INLINE void console_port_latch_rise(console_port_t *port) {
    port->latched = true;
    port->shift = 0;
}

CONSOLE_PORT_INLINE void console_port_load(console_port_t *port, uint32_t word) {
    port->latched = false;
    port->shift = word;
    port->clocks = 0;
}

// Bits past the end of the report read as 1.
CONSOLE_PORT_INLINE void console_port_shift(console_port_t *port) {
    port->shift = (port->shift << 1) | 1;
    if (port->clocks != UINT8_MAX) {
        port->clocks++;
    }
}
