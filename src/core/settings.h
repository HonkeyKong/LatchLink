// User settings: limits, stored format, and the web API's form and JSON
// encodings. Platform independent; flash access is in firmware/settings_store.c.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "input_pad.h"
#include "input_state.h"
#include "output_protocol.h"

#define SETTINGS_SCALE_Q8_MIN 1
#define SETTINGS_SCALE_Q8_MAX (16 * INPUT_ONE)
#define SETTINGS_MAX_PENDING_MIN 1
#define SETTINGS_MAX_PENDING_MAX 1023

#define SETTINGS_SSID_MAX 32
#define SETTINGS_PASSWORD_MIN 8 // WPA2 passphrase limits
#define SETTINGS_PASSWORD_MAX 63

// Fits one RP2040 flash page.
#define SETTINGS_RECORD_SIZE 128
// Enough for settings_write_json() with every character escaped.
#define SETTINGS_JSON_MAX 384

typedef struct {
    output_protocol_t output;     // with a mouse: SNES mouse or Vaus
    output_protocol_t pad_output; // with a gamepad: NES or SNES controller
    input_pad_map_t pad_map;
    input_mouse_config_t mouse;
    bool apply_sensitivity_curve;
    bool restore_unread_motion;
    char ssid[SETTINGS_SSID_MAX + 1];         // empty = run the setup network
    char password[SETTINGS_PASSWORD_MAX + 1]; // empty = open network
} settings_t;

settings_t settings_defaults(int32_t scale_q8, int32_t max_pending);
bool settings_valid(const settings_t *settings);

void settings_encode(const settings_t *settings, uint32_t sequence,
                     uint8_t record[SETTINGS_RECORD_SIZE]);
// Leaves the outputs alone and returns false unless the record is intact. Gamepad
// settings, which older records lack, then keep their value in `settings`.
bool settings_decode(const uint8_t record[SETTINGS_RECORD_SIZE],
                     settings_t *settings, uint32_t *sequence);

// Apply an application/x-www-form-urlencoded body. All or nothing: an unknown
// key, a malformed value or an invalid result leaves `settings` unchanged.
bool settings_apply_mouse_form(settings_t *settings, const char *body, size_t len);
// Requires `ssid`. Without `password`, the stored one is kept if the SSID is
// unchanged, otherwise the network is taken to be open.
bool settings_apply_wifi_form(settings_t *settings, const char *body, size_t len);

// Writes the members of a JSON object, without the braces. The password is
// reported only as present or absent. Returns the length, or 0 if out of space.
size_t settings_write_json(const settings_t *settings, char *out, size_t size);
