// What LatchLink pretends to be. The values are stored in flash and used by the
// web API, so don't renumber them.
#pragma once

typedef enum {
    OUTPUT_SNES_MOUSE = 0,
    OUTPUT_VAUS = 1,
    OUTPUT_NES_PAD = 2,
    OUTPUT_SNES_PAD = 3,
} output_protocol_t;
