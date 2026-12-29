#include "snes_mouse_port.h"

#include <string.h>

#include "console_ram.h"

// Number of clocks after which each field has been completely read.
#define BUTTONS_READ_CLOCKS 16
#define Y_READ_CLOCKS 24
#define X_READ_CLOCKS 32

void snes_mouse_port_init(snes_mouse_port_t *mouse_port) {
    memset(mouse_port, 0, sizeof(*mouse_port));
    mouse_port->apply_sensitivity_curve = true;
    mouse_port->restore_unread_motion = true;
}

void CONSOLE_RAM_FUNC(snes_mouse_port_latch_rise)(snes_mouse_port_t *mouse_port, input_mouse_t *mouse) {
    uint8_t clocks = mouse_port->port.clocks;
    const input_mouse_sample_t *sent = &mouse_port->in_flight;

    if (mouse_port->restore_unread_motion) {
        input_mouse_restore(mouse,
                            clocks < X_READ_CLOCKS ? sent->dx : 0,
                            clocks < Y_READ_CLOCKS ? sent->dy : 0,
                            clocks < BUTTONS_READ_CLOCKS ? sent->pressed : 0);
    }
    // Field by field: clearing the struct compiles to a memset() call, which the
    // Pico SDK keeps in flash (see console_ram.h).
    mouse_port->in_flight.dx = 0;
    mouse_port->in_flight.dy = 0;
    mouse_port->in_flight.buttons = 0;
    mouse_port->in_flight.pressed = 0;

    console_port_latch_rise(&mouse_port->port);
}

void CONSOLE_RAM_FUNC(snes_mouse_port_latch_fall)(snes_mouse_port_t *mouse_port, input_mouse_t *mouse) {
    input_mouse_sample_t sample = input_mouse_take(mouse, SNES_MOUSE_MAX_MAGNITUDE);
    snes_mouse_fields_t fields = {
        .dx = sample.dx,
        .dy = sample.dy,
        .left = (sample.buttons & INPUT_BUTTON_LEFT) != 0,
        .right = (sample.buttons & INPUT_BUTTON_RIGHT) != 0,
        .sensitivity = mouse_port->sensitivity,
        .apply_sensitivity_curve = mouse_port->apply_sensitivity_curve,
    };

    mouse_port->in_flight = sample;
    console_port_load(&mouse_port->port, snes_mouse_build_report(&fields, &mouse_port->signs));
}
