#include <string.h>

#include "check.h"
#include "settings.h"

static bool mouse_form(settings_t *settings, const char *body) {
    return settings_apply_mouse_form(settings, body, strlen(body));
}

static bool wifi_form(settings_t *settings, const char *body) {
    return settings_apply_wifi_form(settings, body, strlen(body));
}

static settings_t sample(void) {
    settings_t settings = settings_defaults(77, 1000);
    settings.output = OUTPUT_VAUS;
    settings.mouse.invert_y = true;
    settings.restore_unread_motion = false;
    settings.pad_output = OUTPUT_SNES_PAD;
    settings.pad_map = (input_pad_map_t){{1, 2, 3, 4, 5, 6, 0, 32}};
    strcpy(settings.ssid, "home");
    strcpy(settings.password, "hunter2hunter2");
    return settings;
}

static void test_defaults(void) {
    settings_t settings = settings_defaults(256, 127);
    CHECK(settings_valid(&settings));
    CHECK_EQ(settings.output, OUTPUT_SNES_MOUSE);
    CHECK_EQ(settings.pad_output, OUTPUT_NES_PAD);
    CHECK_EQ(settings.pad_map.source[PAD_MAP_B], 2);
    CHECK_EQ(settings.mouse.scale_q8, 256);
    CHECK_EQ(settings.mouse.max_pending, 127);
    CHECK(settings.apply_sensitivity_curve);
    CHECK(settings.restore_unread_motion);
    CHECK_EQ(settings.ssid[0], 0);
}

static void test_record_round_trip(void) {
    settings_t in = sample();
    settings_t out = settings_defaults(5, 5);
    uint8_t record[SETTINGS_RECORD_SIZE];
    uint32_t sequence = 0;

    // Longest strings, which have no terminator in the record.
    memset(in.ssid, 's', SETTINGS_SSID_MAX);
    in.ssid[SETTINGS_SSID_MAX] = '\0';
    memset(in.password, 'p', SETTINGS_PASSWORD_MAX);
    in.password[SETTINGS_PASSWORD_MAX] = '\0';

    settings_encode(&in, 0x89abcdef, record);
    CHECK(settings_decode(record, &out, &sequence));
    CHECK_EQ(sequence, 0x89abcdef);
    CHECK_EQ(out.output, OUTPUT_VAUS);
    CHECK_EQ(out.pad_output, OUTPUT_SNES_PAD);
    CHECK(memcmp(&out.pad_map, &in.pad_map, sizeof(in.pad_map)) == 0);
    CHECK_EQ(out.mouse.scale_q8, 77);
    CHECK_EQ(out.mouse.max_pending, 1000);
    CHECK(!out.mouse.swap_xy);
    CHECK(!out.mouse.invert_x);
    CHECK(out.mouse.invert_y);
    CHECK(out.apply_sensitivity_curve);
    CHECK(!out.restore_unread_motion);
    CHECK(strcmp(out.ssid, in.ssid) == 0);
    CHECK(strcmp(out.password, in.password) == 0);
}

// The byte that holds the output was always written as 0 before it had a use.
static void test_old_records_mean_snes_mouse(void) {
    settings_t settings = sample();
    uint8_t vaus[SETTINGS_RECORD_SIZE];
    uint8_t mouse[SETTINGS_RECORD_SIZE];

    settings_encode(&settings, 1, vaus);
    settings.output = OUTPUT_SNES_MOUSE;
    settings_encode(&settings, 1, mouse);
    CHECK_EQ(vaus[111], 1);
    CHECK_EQ(mouse[111], 0);
    CHECK(memcmp(vaus, mouse, 111) == 0);
}

// A record in the format from before gamepad support, built by hand: SSID "home",
// Vaus, scale 77, and zeros from the output byte to the checksum.
static void test_old_records_keep_pad_defaults(void) {
    static const uint8_t old[SETTINGS_RECORD_SIZE] = {
        [0] = 0x4c, 0x4c, 0x4e, 0x4b, 0x01, 0x08, 0xe8, 0x03,
        [8] = 0x07, 0x00, 0x00, 0x00, 0x4d, 0x00, 0x00, 0x00,
        [16] = 0x68, 0x6f, 0x6d, 0x65,
        [111] = 0x01,
        [124] = 0xea, 0x32, 0xa0, 0x72,
    };
    settings_t out = settings_defaults(5, 5);
    uint32_t sequence = 0;
    out.pad_output = OUTPUT_SNES_PAD;
    CHECK(settings_decode(old, &out, &sequence));
    CHECK_EQ(sequence, 7);
    CHECK_EQ(out.output, OUTPUT_VAUS);
    CHECK_EQ(out.mouse.scale_q8, 77);
    CHECK(strcmp(out.ssid, "home") == 0);
    CHECK_EQ(out.pad_output, OUTPUT_SNES_PAD);
    CHECK_EQ(out.pad_map.source[PAD_MAP_START], 10);
}

static void test_record_rejects_damage(void) {
    settings_t in = sample();
    settings_t out = settings_defaults(5, 5);
    uint8_t record[SETTINGS_RECORD_SIZE];
    uint32_t sequence = 42;

    memset(record, 0xff, sizeof(record)); // erased flash
    CHECK(!settings_decode(record, &out, &sequence));

    settings_encode(&in, 1, record);
    for (size_t i = 0; i < sizeof(record); i++) {
        record[i] ^= 0x10;
        CHECK(!settings_decode(record, &out, &sequence));
        record[i] ^= 0x10;
    }

    in.mouse.scale_q8 = 0; // intact, but out of range
    settings_encode(&in, 1, record);
    CHECK(!settings_decode(record, &out, &sequence));

    in = sample();
    in.output = OUTPUT_NES_PAD; // not something a mouse can act as
    settings_encode(&in, 1, record);
    CHECK(!settings_decode(record, &out, &sequence));

    in = sample();
    in.pad_output = OUTPUT_VAUS;
    settings_encode(&in, 1, record);
    CHECK(!settings_decode(record, &out, &sequence));

    in = sample();
    in.pad_map.source[PAD_MAP_R] = PAD_MAP_SOURCE_MAX + 1;
    settings_encode(&in, 1, record);
    CHECK(!settings_decode(record, &out, &sequence));

    CHECK_EQ(out.mouse.scale_q8, 5);
    CHECK_EQ(sequence, 42);
}

static void test_mouse_form(void) {
    settings_t settings = sample();
    CHECK(mouse_form(&settings, "scale_q8=128&max_pending=200&swap_xy=1&invert_x=1"
                                "&invert_y=0&curve=0&restore=1"));
    CHECK_EQ(settings.mouse.scale_q8, 128);
    CHECK_EQ(settings.mouse.max_pending, 200);
    CHECK(settings.mouse.swap_xy);
    CHECK(settings.mouse.invert_x);
    CHECK(!settings.mouse.invert_y);
    CHECK(!settings.apply_sensitivity_curve);
    CHECK(settings.restore_unread_motion);
    CHECK(strcmp(settings.ssid, "home") == 0);

    CHECK_EQ(settings.output, OUTPUT_VAUS);
    CHECK(mouse_form(&settings, "output=0"));
    CHECK_EQ(settings.output, OUTPUT_SNES_MOUSE);
    CHECK(mouse_form(&settings, "output=1"));
    CHECK_EQ(settings.output, OUTPUT_VAUS);

    CHECK(mouse_form(&settings, "pad_output=2&pad_b=11&pad_y=12&pad_select=13&pad_start=14"
                                "&pad_a=15&pad_x=16&pad_l=17&pad_r=0"));
    CHECK_EQ(settings.pad_output, OUTPUT_NES_PAD);
    static const uint8_t sources[PAD_MAP_COUNT] = {11, 12, 13, 14, 15, 16, 17, 0};
    CHECK(memcmp(settings.pad_map.source, sources, sizeof(sources)) == 0);
    CHECK_EQ(settings.output, OUTPUT_VAUS);

    CHECK(mouse_form(&settings, "scale_q8=1"));
    CHECK_EQ(settings.mouse.max_pending, 200);
    CHECK(mouse_form(&settings, "scale_q8=4096&max_pending=1023"));
}

static void test_mouse_form_rejects(void) {
    static const char *const bodies[] = {
        "scale_q8=0", "scale_q8=4097", "scale_q8=-1", "scale_q8=", "scale_q8=1x",
        "scale_q8=99999999999999999999", "max_pending=0", "max_pending=1024",
        "output=2", "pad_output=1", "pad_output=4", "pad_b=33", "pad_b=", "pad_c=1", "output=", "output=vaus", "swap_xy=2", "swap_xy=", "swap_xy", "=1", "&", "unknown=1", "ssid=x",
        "averyveryverylongkey=1", "scale_q8=%3", "scale_q8=%zz", "scale_q8=1%00",
        "scale_q8=5&swap_xy=9", // the valid first field must not stick
    };
    for (size_t i = 0; i < sizeof(bodies) / sizeof(bodies[0]); i++) {
        settings_t settings = sample();
        CHECK(!mouse_form(&settings, bodies[i]));
        CHECK_EQ(settings.mouse.scale_q8, 77);
        CHECK_EQ(settings.mouse.max_pending, 1000);
    }
}

static void test_wifi_form(void) {
    settings_t settings = sample();

    CHECK(wifi_form(&settings, "ssid=home")); // same network keeps the password
    CHECK(strcmp(settings.password, "hunter2hunter2") == 0);
    CHECK(wifi_form(&settings, "ssid=caf%C3%A9+net&password=a%26b%3Dc%25+%2Bd"));
    CHECK(strcmp(settings.ssid, "caf\xc3\xa9 net") == 0);
    CHECK(strcmp(settings.password, "a&b=c% +d") == 0);
    CHECK(wifi_form(&settings, "ssid=other")); // another network doesn't
    CHECK_EQ(settings.password[0], 0);

    settings = sample();
    CHECK(wifi_form(&settings, "password=&ssid=home")); // explicitly open
    CHECK_EQ(settings.password[0], 0);

    settings = sample();
    CHECK(wifi_form(&settings, "ssid=")); // forget the network
    CHECK_EQ(settings.ssid[0], 0);
    CHECK_EQ(settings.password[0], 0);
    CHECK_EQ(settings.mouse.scale_q8, 77);
}

static void test_wifi_form_limits(void) {
    char body[128];
    settings_t settings = sample();

    snprintf(body, sizeof(body), "ssid=%032d", 0);
    CHECK(wifi_form(&settings, body));
    settings = sample();
    snprintf(body, sizeof(body), "ssid=%033d", 0);
    CHECK(!wifi_form(&settings, body));
    snprintf(body, sizeof(body), "ssid=a&password=%063d", 0);
    CHECK(wifi_form(&settings, body));
    settings = sample();
    snprintf(body, sizeof(body), "ssid=a&password=%064d", 0);
    CHECK(!wifi_form(&settings, body));
    CHECK(!wifi_form(&settings, "ssid=a&password=7654321"));
    CHECK(!wifi_form(&settings, "password=longenough"));
    CHECK(!wifi_form(&settings, ""));
    CHECK(!wifi_form(&settings, "ssid=a%0Ab"));
    CHECK(!wifi_form(&settings, "ssid=a&scale_q8=1"));
    CHECK(strcmp(settings.ssid, "home") == 0);
}

static void test_json(void) {
    char json[SETTINGS_JSON_MAX];
    settings_t settings = sample();
    strcpy(settings.ssid, "a\"b\\c");
    const char *expected =
        "\"output\":1,\"scale_q8\":77,\"max_pending\":1000,\"swap_xy\":0,\"invert_x\":0,\"invert_y\":1,"
        "\"curve\":1,\"restore\":0,"
        "\"pad_output\":3,\"pad_b\":1,\"pad_y\":2,\"pad_select\":3,\"pad_start\":4,"
        "\"pad_a\":5,\"pad_x\":6,\"pad_l\":0,\"pad_r\":32,"
        "\"ssid\":\"a\\\"b\\\\c\",\"has_password\":1";
    CHECK_EQ(settings_write_json(&settings, json, sizeof(json)), strlen(expected));
    CHECK(strcmp(json, expected) == 0);
    CHECK_EQ(settings_write_json(&settings, json, strlen(expected)), 0);

    settings = settings_defaults(SETTINGS_SCALE_Q8_MAX, SETTINGS_MAX_PENDING_MAX);
    memset(settings.ssid, '"', SETTINGS_SSID_MAX);
    memset(settings.pad_map.source, PAD_MAP_SOURCE_MAX, PAD_MAP_COUNT);
    CHECK(settings_write_json(&settings, json, sizeof(json)) > 0);
}

int main(void) {
    test_defaults();
    test_record_round_trip();
    test_old_records_mean_snes_mouse();
    test_old_records_keep_pad_defaults();
    test_record_rejects_damage();
    test_mouse_form();
    test_mouse_form_rejects();
    test_wifi_form();
    test_wifi_form_limits();
    test_json();
    return CHECK_RESULT();
}
