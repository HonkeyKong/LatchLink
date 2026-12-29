#include "xinput_report.h"

#include "input_pad.h"

#define MESSAGE_INPUT 0x00
#define OFFSET_BUTTONS 2
#define OFFSET_LEFT_TRIGGER 4
#define OFFSET_RIGHT_TRIGGER 5
#define OFFSET_X 6
#define OFFSET_Y 8
#define LENGTH_USED 10

#define TRIGGER_PRESS 64 // of 255
#define STICK_DIVISOR (32768 / HID_GAMEPAD_AXIS_ONE)

#define BUTTON(number) ((uint32_t)1 << ((number) - 1))

static int32_t read_stick(const uint8_t *data) {
    return (int16_t)(data[0] | data[1] << 8) / STICK_DIVISOR;
}

bool xinput_report_decode(const uint8_t *report, uint16_t len, hid_gamepad_sample_t *out) {
    // By bit in the report's button field.
    static const uint16_t directions[] = {PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT};
    static const uint32_t buttons[16] = {
        [4] = BUTTON(10), // Start
        [5] = BUTTON(9),  // Back
        [6] = BUTTON(11), // left stick
        [7] = BUTTON(12), // right stick
        [8] = BUTTON(5),  // LB
        [9] = BUTTON(6),  // RB
        [10] = BUTTON(13), // Guide
        [12] = BUTTON(2), // A
        [13] = BUTTON(3), // B
        [14] = BUTTON(1), // X
        [15] = BUTTON(4), // Y
    };

    if (len < LENGTH_USED || report[0] != MESSAGE_INPUT) {
        return false;
    }
    uint32_t held = report[OFFSET_BUTTONS] | (uint32_t)report[OFFSET_BUTTONS + 1] << 8;
    out->buttons = 0;
    out->directions = 0;
    for (int i = 0; i < 16; i++) {
        if (held >> i & 1) {
            out->buttons |= buttons[i];
            out->directions |= i < 4 ? directions[i] : 0;
        }
    }
    if (report[OFFSET_LEFT_TRIGGER] >= TRIGGER_PRESS) {
        out->buttons |= BUTTON(7);
    }
    if (report[OFFSET_RIGHT_TRIGGER] >= TRIGGER_PRESS) {
        out->buttons |= BUTTON(8);
    }
    out->x = read_stick(&report[OFFSET_X]);
    out->y = -read_stick(&report[OFFSET_Y]); // the report counts up as positive
    return true;
}
