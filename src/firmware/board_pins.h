// Console-side GPIO roles, see docs/WIRING.md. All of these lines need
// 5 V <-> 3.3 V interface circuitry.
#pragma once

// Latch, console OUT0.
#define CONSOLE_LATCH_GPIO 5
// Controller port clock ($4017 output enable on NES port 2).
#define CONSOLE_CLOCK_GPIO 13
// Controller port data lines, all active low. The SNES mouse and both
// controllers use D0, the Vaus paddle D3 and D4, which only NES port 2 has.
#define CONSOLE_D0_GPIO 8
#define CONSOLE_D3_GPIO 11
#define CONSOLE_D4_GPIO 12
