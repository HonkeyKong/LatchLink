// Picks the output protocol from the USB devices attached. Mice and gamepads each
// have an output of their own, and the active device's is used.
#pragma once

#include <stdbool.h>

#include "output_protocol.h"

typedef enum {
    INPUT_SOURCE_MOUSE,
    INPUT_SOURCE_PAD,
    INPUT_SOURCE_COUNT
} input_source_t;

typedef struct {
    output_protocol_t output[INPUT_SOURCE_COUNT];
    bool attached[INPUT_SOURCE_COUNT];
    input_source_t active; // stays put when nothing is attached
} output_select_t;

void output_select_attach(output_select_t *select, input_source_t source);
void output_select_detach(output_select_t *select, input_source_t source);
// A button was pressed. With both kinds attached, this is what switches.
void output_select_press(output_select_t *select, input_source_t source);
output_protocol_t output_select_protocol(const output_select_t *select);
