#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pico/critical_section.h"

#include "input_pad.h"
#include "input_state.h"
#include "output_protocol.h"

// Register the shared state the TinyUSB callbacks write into.
void usb_host_init(input_mouse_t *mouse, input_pad_t *pad, critical_section_t *lock);

// What to act as with a mouse and with a gamepad, and the gamepad's button map.
// The console port must be running.
void usb_host_configure(output_protocol_t mouse_output, output_protocol_t pad_output,
                        const input_pad_map_t *map);

// The mouse that owns the input. Returns false if there is none.
bool usb_host_mouse_id(uint16_t *vid, uint16_t *pid);

// The gamepad that owns the input, and the USB buttons it is holding, button 1 in
// bit 0. Returns false if there is none.
bool usb_host_gamepad_id(uint16_t *vid, uint16_t *pid, uint32_t *buttons);
