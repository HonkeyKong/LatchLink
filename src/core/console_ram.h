// Placement for everything core 1 runs or reads after startup. On the RP2040 it
// must be in RAM: saving settings turns off flash access while the console port
// keeps running, so a single flash fetch from core 1 would hang it. The firmware
// build checks this with tools/check_core1_ram.py.
#pragma once

#ifdef PICO_ON_DEVICE
#include "pico.h"
#define CONSOLE_RAM_FUNC(name) __not_in_flash_func(name)
#define CONSOLE_RAM_DATA(name) __not_in_flash(name)
#else
#define CONSOLE_RAM_FUNC(name) name
#define CONSOLE_RAM_DATA(name)
#endif
