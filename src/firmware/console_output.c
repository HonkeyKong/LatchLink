// Core 1 console serializer.
//
// Latch is polled as a level and the data lines are written directly. Clock
// edges come from a PIO program that queues them, because several can arrive
// while a latch is being handled.
#include "console_output.h"

#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"

#include "board_pins.h"
#include "console_clock.pio.h"
#include "pad_port.h"
#include "snes_mouse_port.h"
#include "vaus_port.h"

#define CONSOLE_PIO pio0

#define D0_MASK (1u << CONSOLE_D0_GPIO)
#define D3_MASK (1u << CONSOLE_D3_GPIO)
#define D4_MASK (1u << CONSOLE_D4_GPIO)
#define DATA_MASK (D0_MASK | D3_MASK | D4_MASK)

static input_mouse_t *shared_mouse;
static const input_pad_t *shared_pad;
static critical_section_t *shared_lock;
static snes_mouse_port_t mouse_port;
static vaus_port_t vaus_port;
static console_port_t pad_port;
static volatile output_protocol_t requested_protocol;
static uint clock_sm;
static volatile bool running;

// The data lines are active low, so a logical 1 pulls its line low.
static inline void drive_output(uint32_t ones) {
    gpio_put_masked(DATA_MASK, ~ones);
}

// Logical 1s on the data lines. Lines the protocol doesn't use stay released.
static inline __attribute__((always_inline)) uint32_t output_ones(output_protocol_t protocol) {
    if (protocol == OUTPUT_VAUS) {
        return (vaus_port_fire(&vaus_port) ? D3_MASK : 0)
             | (vaus_port_knob(&vaus_port) ? D4_MASK : 0);
    }
    if (protocol == OUTPUT_SNES_MOUSE) {
        return snes_mouse_port_output(&mouse_port) ? D0_MASK : 0;
    }
    return console_port_output(&pad_port) ? D0_MASK : 0;
}

// Never waits for core 0, see vaus_port.h. The unsafe lock calls only leave out
// disabling interrupts, and core 1 has none enabled.
static inline __attribute__((always_inline)) void vaus_latch_rise(void) {
    if (spin_try_lock_unsafe(shared_lock->spin_lock)) {
        __mem_fence_acquire();
        vaus_port_sample(&vaus_port, shared_mouse);
        spin_unlock_unsafe(shared_lock->spin_lock);
    }
    vaus_port_latch_rise(&vaus_port);
}

// Runs from RAM, along with everything it calls, so core 0's flash traffic can't
// delay it and it keeps going while flash is being written (see console_ram.h).
// Must stay noinline, or the loop gets merged into its caller, which is in flash.
static void __noinline __time_critical_func(console_loop)(void) {
    const uint sm = clock_sm;
    bool latched = false;
    uint32_t driven = 0;
    output_protocol_t protocol = OUTPUT_SNES_MOUSE;
    running = true;

    while (true) {
        bool latch_now = gpio_get(CONSOLE_LATCH_GPIO);
        if (latch_now != latched) {
            latched = latch_now;
            if (latched) {
                // Only here, so that a report is never cut short.
                protocol = requested_protocol;
            }
            if (protocol == OUTPUT_VAUS) {
                if (latched) {
                    vaus_latch_rise();
                }
            } else if (protocol != OUTPUT_SNES_MOUSE) {
                if (latched) {
                    pad_port_latch_rise(&pad_port, shared_pad->held, protocol == OUTPUT_SNES_PAD);
                } else {
                    pad_port_latch_fall(&pad_port);
                }
            } else {
                critical_section_enter_blocking(shared_lock);
                if (latched) {
                    snes_mouse_port_latch_rise(&mouse_port, shared_mouse);
                } else {
                    snes_mouse_port_latch_fall(&mouse_port, shared_mouse);
                }
                critical_section_exit(shared_lock);
            }
        }

        if (!pio_sm_is_rx_fifo_empty(CONSOLE_PIO, sm)) {
            (void)pio_sm_get(CONSOLE_PIO, sm);
            if (protocol == OUTPUT_VAUS) {
                vaus_port_clock(&vaus_port);
            } else if (protocol != OUTPUT_SNES_MOUSE) {
                pad_port_clock(&pad_port, shared_pad->held, protocol == OUTPUT_SNES_PAD);
            } else {
                snes_mouse_port_clock(&mouse_port);
            }
        }

        uint32_t ones = output_ones(protocol);
        if (ones != driven) {
            driven = ones;
            drive_output(ones);
        }
    }
}

static void clock_capture_init(void) {
    clock_sm = (uint)pio_claim_unused_sm(CONSOLE_PIO, true);
    uint offset = pio_add_program(CONSOLE_PIO, &console_clock_program);
    pio_sm_config config = console_clock_program_get_default_config(offset);
    sm_config_set_in_pins(&config, CONSOLE_CLOCK_GPIO);
    sm_config_set_jmp_pin(&config, CONSOLE_CLOCK_GPIO);
    pio_sm_init(CONSOLE_PIO, clock_sm, offset, &config);
    pio_sm_set_enabled(CONSOLE_PIO, clock_sm, true);
}

static void core1_entry(void) {
    gpio_init(CONSOLE_LATCH_GPIO);
    gpio_init(CONSOLE_CLOCK_GPIO);
    gpio_init_mask(DATA_MASK);
    drive_output(0); // before enabling the outputs, so they don't glitch low
    gpio_set_dir_out_masked(DATA_MASK);
    clock_capture_init();
    console_loop();
}

void console_output_start(input_mouse_t *mouse, const input_pad_t *pad, critical_section_t *lock,
                          output_protocol_t protocol) {
    shared_mouse = mouse;
    shared_pad = pad;
    shared_lock = lock;
    requested_protocol = protocol;
    snes_mouse_port_init(&mouse_port);
    vaus_port_init(&vaus_port);
    multicore_reset_core1();
    multicore_launch_core1(core1_entry);
    while (!running) {
        tight_loop_contents();
    }
}

void console_output_set_protocol(output_protocol_t protocol) {
    requested_protocol = protocol;
}

void console_output_set_mouse_options(bool apply_sensitivity_curve, bool restore_unread_motion) {
    critical_section_enter_blocking(shared_lock);
    mouse_port.apply_sensitivity_curve = apply_sensitivity_curve;
    mouse_port.restore_unread_motion = restore_unread_motion;
    critical_section_exit(shared_lock);
}
