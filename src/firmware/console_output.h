#pragma once

#include "pico/critical_section.h"

#include "input_pad.h"
#include "input_state.h"
#include "output_protocol.h"

// Start the console port on core 1. `mouse` must only be touched with `lock` held;
// `pad` needs no lock.
// Returns once core 1 runs entirely from RAM, after which flash can be written.
void console_output_start(input_mouse_t *mouse, const input_pad_t *pad, critical_section_t *lock,
                          output_protocol_t protocol);

// Applies from the next latch.
void console_output_set_protocol(output_protocol_t protocol);

// SNES mouse only. Takes the lock itself.
void console_output_set_mouse_options(bool apply_sensitivity_curve, bool restore_unread_motion);
