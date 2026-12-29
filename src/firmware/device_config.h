// Settings in use, and their copy in flash. Core 0 only.
#pragma once

#include <stdbool.h>

#include "pico/critical_section.h"

#include "input_state.h"
#include "settings.h"

// Load the saved settings, or `defaults` if there are none, and apply them.
void device_config_init(input_mouse_t *mouse, critical_section_t *lock, const settings_t *defaults);

const settings_t *device_config_current(void);

// Save to flash, then apply. Changes nothing and returns false if saving fails.
// Interrupts are off on core 0 for the length of a sector erase, typically tens
// of milliseconds. The console port keeps running.
bool device_config_update(const settings_t *settings);
