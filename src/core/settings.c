#include "settings.h"

#include <stdio.h>
#include <string.h>

#define RECORD_MAGIC 0x4b4e4c4cu // "LLNK"
#define RECORD_VERSION 1

// Record layout, little endian.
#define OFFSET_MAGIC 0
#define OFFSET_VERSION 4
#define OFFSET_FLAGS 5
#define OFFSET_MAX_PENDING 6
#define OFFSET_SEQUENCE 8
#define OFFSET_SCALE 12
#define OFFSET_SSID 16
#define OFFSET_PASSWORD (OFFSET_SSID + SETTINGS_SSID_MAX)
// Zero, meaning SNES mouse, in records from before there was a choice.
#define OFFSET_OUTPUT (OFFSET_PASSWORD + SETTINGS_PASSWORD_MAX)
// Zero in records from before gamepads, never a valid gamepad output.
#define OFFSET_PAD_OUTPUT (OFFSET_OUTPUT + 1)
#define OFFSET_PAD_MAP (OFFSET_PAD_OUTPUT + 1)
#define OFFSET_CRC (SETTINGS_RECORD_SIZE - 4)

#define FLAG_SWAP_XY 0x01
#define FLAG_INVERT_X 0x02
#define FLAG_INVERT_Y 0x04
#define FLAG_CURVE 0x08
#define FLAG_RESTORE 0x10

_Static_assert(OFFSET_PAD_MAP + PAD_MAP_COUNT <= OFFSET_CRC, "record too small");

settings_t settings_defaults(int32_t scale_q8, int32_t max_pending) {
    settings_t settings = {
        .output = OUTPUT_SNES_MOUSE,
        .pad_output = OUTPUT_NES_PAD,
        .pad_map = input_pad_default_map(),
        .mouse = input_mouse_default_config(),
        .apply_sensitivity_curve = true,
        .restore_unread_motion = true,
    };
    settings.mouse.scale_q8 = scale_q8;
    settings.mouse.max_pending = max_pending;
    return settings;
}

static bool printable(const char *text) {
    for (; *text != '\0'; text++) {
        unsigned char c = (unsigned char)*text;
        if (c < 0x20 || c == 0x7f) {
            return false;
        }
    }
    return true;
}

bool settings_valid(const settings_t *settings) {
    const input_mouse_config_t *mouse = &settings->mouse;
    size_t password_len = strlen(settings->password);

    return (settings->output == OUTPUT_SNES_MOUSE || settings->output == OUTPUT_VAUS)
        && (settings->pad_output == OUTPUT_NES_PAD || settings->pad_output == OUTPUT_SNES_PAD)
        && input_pad_map_valid(&settings->pad_map)
        && mouse->scale_q8 >= SETTINGS_SCALE_Q8_MIN
        && mouse->scale_q8 <= SETTINGS_SCALE_Q8_MAX
        && mouse->max_pending >= SETTINGS_MAX_PENDING_MIN
        && mouse->max_pending <= SETTINGS_MAX_PENDING_MAX
        && printable(settings->ssid)
        && printable(settings->password)
        && (password_len == 0 || password_len >= SETTINGS_PASSWORD_MIN);
}

static void put_u32(uint8_t *out, uint32_t value) {
    for (int i = 0; i < 4; i++) {
        out[i] = (uint8_t)(value >> (8 * i));
    }
}

static uint32_t get_u32(const uint8_t *in) {
    return (uint32_t)in[0] | (uint32_t)in[1] << 8 | (uint32_t)in[2] << 16 | (uint32_t)in[3] << 24;
}

// CRC-32 (IEEE 802.3), bitwise because it runs once per boot or save.
static uint32_t crc32(const uint8_t *data, size_t len) {
    uint32_t crc = UINT32_MAX;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
        }
    }
    return ~crc;
}

void settings_encode(const settings_t *settings, uint32_t sequence,
                     uint8_t record[SETTINGS_RECORD_SIZE]) {
    uint8_t flags = (settings->mouse.swap_xy ? FLAG_SWAP_XY : 0)
                  | (settings->mouse.invert_x ? FLAG_INVERT_X : 0)
                  | (settings->mouse.invert_y ? FLAG_INVERT_Y : 0)
                  | (settings->apply_sensitivity_curve ? FLAG_CURVE : 0)
                  | (settings->restore_unread_motion ? FLAG_RESTORE : 0);

    memset(record, 0, SETTINGS_RECORD_SIZE);
    put_u32(&record[OFFSET_MAGIC], RECORD_MAGIC);
    record[OFFSET_VERSION] = RECORD_VERSION;
    record[OFFSET_FLAGS] = flags;
    record[OFFSET_MAX_PENDING] = (uint8_t)settings->mouse.max_pending;
    record[OFFSET_MAX_PENDING + 1] = (uint8_t)(settings->mouse.max_pending >> 8);
    put_u32(&record[OFFSET_SEQUENCE], sequence);
    put_u32(&record[OFFSET_SCALE], (uint32_t)settings->mouse.scale_q8);
    memcpy(&record[OFFSET_SSID], settings->ssid, strlen(settings->ssid));
    memcpy(&record[OFFSET_PASSWORD], settings->password, strlen(settings->password));
    record[OFFSET_OUTPUT] = (uint8_t)settings->output;
    record[OFFSET_PAD_OUTPUT] = (uint8_t)settings->pad_output;
    memcpy(&record[OFFSET_PAD_MAP], settings->pad_map.source, PAD_MAP_COUNT);
    put_u32(&record[OFFSET_CRC], crc32(record, OFFSET_CRC));
}

bool settings_decode(const uint8_t record[SETTINGS_RECORD_SIZE],
                     settings_t *settings, uint32_t *sequence) {
    if (get_u32(&record[OFFSET_MAGIC]) != RECORD_MAGIC
        || record[OFFSET_VERSION] != RECORD_VERSION
        || get_u32(&record[OFFSET_CRC]) != crc32(record, OFFSET_CRC)) {
        return false;
    }

    uint8_t flags = record[OFFSET_FLAGS];
    settings_t decoded = {
        .output = (output_protocol_t)record[OFFSET_OUTPUT],
        .pad_output = settings->pad_output,
        .pad_map = settings->pad_map,
        .mouse = {
            .scale_q8 = (int32_t)get_u32(&record[OFFSET_SCALE]),
            .swap_xy = (flags & FLAG_SWAP_XY) != 0,
            .invert_x = (flags & FLAG_INVERT_X) != 0,
            .invert_y = (flags & FLAG_INVERT_Y) != 0,
            .max_pending = record[OFFSET_MAX_PENDING] | record[OFFSET_MAX_PENDING + 1] << 8,
        },
        .apply_sensitivity_curve = (flags & FLAG_CURVE) != 0,
        .restore_unread_motion = (flags & FLAG_RESTORE) != 0,
    };
    if (record[OFFSET_PAD_OUTPUT] != 0) {
        decoded.pad_output = (output_protocol_t)record[OFFSET_PAD_OUTPUT];
        memcpy(decoded.pad_map.source, &record[OFFSET_PAD_MAP], PAD_MAP_COUNT);
    }
    memcpy(decoded.ssid, &record[OFFSET_SSID], SETTINGS_SSID_MAX);
    memcpy(decoded.password, &record[OFFSET_PASSWORD], SETTINGS_PASSWORD_MAX);
    if (!settings_valid(&decoded)) {
        return false;
    }

    *settings = decoded;
    *sequence = get_u32(&record[OFFSET_SEQUENCE]);
    return true;
}

typedef struct {
    const char *next;
    const char *end;
    char key[16];
    char value[SETTINGS_PASSWORD_MAX + 1];
} form_t;

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

// Decode up to `stop` or the end of the field. Rejects bad escapes, embedded
// NULs and anything that doesn't fit.
static bool form_token(form_t *form, char stop, char *out, size_t size) {
    size_t len = 0;
    while (form->next < form->end && *form->next != stop && *form->next != '&') {
        char c = *form->next++;
        if (c == '+') {
            c = ' ';
        } else if (c == '%') {
            if (form->end - form->next < 2) {
                return false;
            }
            int high = hex_digit(form->next[0]);
            int low = hex_digit(form->next[1]);
            if (high < 0 || low < 0) {
                return false;
            }
            form->next += 2;
            c = (char)(high << 4 | low);
        }
        if (c == '\0' || len + 1 >= size) {
            return false;
        }
        out[len++] = c;
    }
    out[len] = '\0';
    return true;
}

static bool form_field(form_t *form) {
    if (!form_token(form, '=', form->key, sizeof(form->key))
        || form->next == form->end || *form->next != '=') {
        return false;
    }
    form->next++;
    if (!form_token(form, '&', form->value, sizeof(form->value))) {
        return false;
    }
    if (form->next < form->end) {
        form->next++; // the '&'
    }
    return true;
}

static bool parse_int(const char *text, int32_t *out) {
    int32_t value = 0;
    if (*text == '\0') {
        return false;
    }
    for (; *text != '\0'; text++) {
        // The cutoff is far above every setting's limit and can't overflow.
        if (*text < '0' || *text > '9' || value > 100000) {
            return false;
        }
        value = value * 10 + (*text - '0');
    }
    *out = value;
    return true;
}

static bool parse_bool(const char *text, bool *out) {
    if (strcmp(text, "0") != 0 && strcmp(text, "1") != 0) {
        return false;
    }
    *out = text[0] == '1';
    return true;
}

static bool parse_output(const char *text, output_protocol_t *out) {
    int32_t value;
    if (!parse_int(text, &value)) {
        return false;
    }
    // Which outputs suit which setting is up to settings_valid().
    *out = (output_protocol_t)value;
    return true;
}

static bool parse_pad_source(const char *text, uint8_t *out) {
    int32_t value;
    if (!parse_int(text, &value) || value > PAD_MAP_SOURCE_MAX) {
        return false;
    }
    *out = (uint8_t)value;
    return true;
}

static bool commit(settings_t *settings, const settings_t *updated) {
    if (!settings_valid(updated)) {
        return false;
    }
    *settings = *updated;
    return true;
}

static bool apply_mouse_field(settings_t *settings, const char *key, const char *value) {
    static const char *const pad_keys[PAD_MAP_COUNT] = {
        "pad_b", "pad_y", "pad_select", "pad_start", "pad_a", "pad_x", "pad_l", "pad_r",
    };
    for (int i = 0; i < PAD_MAP_COUNT; i++) {
        if (strcmp(key, pad_keys[i]) == 0) {
            return parse_pad_source(value, &settings->pad_map.source[i]);
        }
    }
    if (strcmp(key, "pad_output") == 0) {
        return parse_output(value, &settings->pad_output);
    }
    if (strcmp(key, "output") == 0) {
        return parse_output(value, &settings->output);
    }
    if (strcmp(key, "scale_q8") == 0) {
        return parse_int(value, &settings->mouse.scale_q8);
    }
    if (strcmp(key, "max_pending") == 0) {
        return parse_int(value, &settings->mouse.max_pending);
    }
    if (strcmp(key, "swap_xy") == 0) {
        return parse_bool(value, &settings->mouse.swap_xy);
    }
    if (strcmp(key, "invert_x") == 0) {
        return parse_bool(value, &settings->mouse.invert_x);
    }
    if (strcmp(key, "invert_y") == 0) {
        return parse_bool(value, &settings->mouse.invert_y);
    }
    if (strcmp(key, "curve") == 0) {
        return parse_bool(value, &settings->apply_sensitivity_curve);
    }
    if (strcmp(key, "restore") == 0) {
        return parse_bool(value, &settings->restore_unread_motion);
    }
    return false;
}

bool settings_apply_mouse_form(settings_t *settings, const char *body, size_t len) {
    settings_t updated = *settings;
    form_t form = { .next = body, .end = body + len };

    while (form.next < form.end) {
        if (!form_field(&form) || !apply_mouse_field(&updated, form.key, form.value)) {
            return false;
        }
    }
    return commit(settings, &updated);
}

bool settings_apply_wifi_form(settings_t *settings, const char *body, size_t len) {
    settings_t updated = *settings;
    form_t form = { .next = body, .end = body + len };
    bool have_ssid = false;
    bool have_password = false;

    while (form.next < form.end) {
        if (!form_field(&form)) {
            return false;
        }
        size_t value_size = strlen(form.value) + 1;
        if (strcmp(form.key, "ssid") == 0 && value_size <= sizeof(updated.ssid)) {
            memcpy(updated.ssid, form.value, value_size);
            have_ssid = true;
        } else if (strcmp(form.key, "password") == 0) {
            memcpy(updated.password, form.value, value_size);
            have_password = true;
        } else {
            return false;
        }
    }

    if (!have_ssid) {
        return false;
    }
    if (updated.ssid[0] == '\0'
        || (!have_password && strcmp(updated.ssid, settings->ssid) != 0)) {
        memset(updated.password, 0, sizeof(updated.password));
    }
    return commit(settings, &updated);
}

size_t settings_write_json(const settings_t *settings, char *out, size_t size) {
    // Control characters are rejected by settings_valid(), which leaves two
    // characters that need escaping.
    char ssid[2 * SETTINGS_SSID_MAX + 1];
    size_t ssid_len = 0;
    for (const char *c = settings->ssid; *c != '\0'; c++) {
        if (*c == '"' || *c == '\\') {
            ssid[ssid_len++] = '\\';
        }
        ssid[ssid_len++] = *c;
    }
    ssid[ssid_len] = '\0';

    const uint8_t *pad = settings->pad_map.source;
    int written = snprintf(out, size,
        "\"output\":%d,\"scale_q8\":%ld,\"max_pending\":%ld,"
        "\"swap_xy\":%d,\"invert_x\":%d,\"invert_y\":%d,"
        "\"curve\":%d,\"restore\":%d,\"pad_output\":%d,"
        "\"pad_b\":%u,\"pad_y\":%u,\"pad_select\":%u,\"pad_start\":%u,"
        "\"pad_a\":%u,\"pad_x\":%u,\"pad_l\":%u,\"pad_r\":%u,"
        "\"ssid\":\"%s\",\"has_password\":%d",
        (int)settings->output, (long)settings->mouse.scale_q8, (long)settings->mouse.max_pending,
        settings->mouse.swap_xy, settings->mouse.invert_x, settings->mouse.invert_y,
        settings->apply_sensitivity_curve, settings->restore_unread_motion,
        (int)settings->pad_output,
        pad[PAD_MAP_B], pad[PAD_MAP_Y], pad[PAD_MAP_SELECT], pad[PAD_MAP_START],
        pad[PAD_MAP_A], pad[PAD_MAP_X], pad[PAD_MAP_L], pad[PAD_MAP_R],
        ssid, settings->password[0] != '\0');
    return written > 0 && (size_t)written < size ? (size_t)written : 0;
}
