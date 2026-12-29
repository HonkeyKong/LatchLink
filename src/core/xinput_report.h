// Decodes the reports of Xbox 360 controllers and the many gamepads that imitate
// them in "XInput" mode. Their layout is fixed; there is no descriptor for it.
// Platform independent.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hid_gamepad_layout.h"

// Buttons get the numbers a PlayStation-style HID gamepad has in the same places,
// so that the default button map fits: X, A, B, Y, LB, RB, LT, RT, Back, Start, left
// stick, right stick, Guide.
//
// Returns false for anything but an input report.
bool xinput_report_decode(const uint8_t *report, uint16_t len, hid_gamepad_sample_t *out);
