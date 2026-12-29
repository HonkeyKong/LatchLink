// Configuration page and its API, on lwIP's httpd.
//
//   GET  /            web/index.html, built into the firmware
//   GET  /api/state   settings and status as JSON
//   POST /api/mouse   mouse and gamepad settings, saved and applied at once
//   POST /api/wifi    network settings, saved, then the board restarts (Wi-Fi
//                     builds only)
//
// Callbacks run from the network's poll function in the main loop, never in an
// interrupt, so they may save to flash.
#include "web_server.h"

#include <stdio.h>
#include <string.h>

#ifdef LATCHLINK_WIFI
#include "hardware/watchdog.h"
#endif
#include "lwip/apps/fs.h"
#include "lwip/apps/httpd.h"
#include "lwip/def.h"
#include "lwip/mem.h"

#include "device_config.h"
#include "usb_host.h"
#ifdef LATCHLINK_WIFI
#include "wifi.h"
#endif

#define URI_STATE "/api/state"
#define URI_MOUSE "/api/mouse"
#define URI_WIFI "/api/wifi"
// Never requested by the page; POST handlers answer with these.
#define URI_INVALID "/api/invalid"
#define URI_FORBIDDEN "/api/forbidden"
#define URI_BUSY "/api/busy"
#define URI_SAVE_FAILED "/api/save-failed"

// The page sends this. A form on another website can't add a header, and a
// script there would need our consent (CORS), so other sites can't change
// settings through the user's browser.
#define REQUIRED_HEADER "\r\nX-LatchLink:"

// Every Wi-Fi character percent-encoded, plus the keys.
#define POST_BODY_MAX (3 * (SETTINGS_SSID_MAX + SETTINGS_PASSWORD_MAX) + 32)
#define STATUS_JSON_MAX 192
#define RESPONSE_MAX (SETTINGS_JSON_MAX + STATUS_JSON_MAX + 128)
// Long enough for the response to reach the browser.
#define RESTART_DELAY_MS 1000

static struct {
    void *connection; // NULL when idle; one POST is handled at a time
    bool wifi;
    int expected;
    size_t received;
    char body[POST_BODY_MAX];
} post;

static bool respond(struct fs_file *file, const char *status, const char *body, size_t body_len) {
    char *response = mem_malloc(RESPONSE_MAX);
    if (response == NULL) {
        return false;
    }
    int len = snprintf(response, RESPONSE_MAX,
                       "HTTP/1.0 %s\r\n"
                       "Content-Type: application/json\r\n"
                       "Cache-Control: no-store\r\n"
                       "Content-Length: %u\r\n\r\n%.*s",
                       status, (unsigned)body_len, (int)body_len, body);
    if (len < 0 || len >= RESPONSE_MAX) {
        mem_free(response);
        return false;
    }
    memset(file, 0, sizeof(*file));
    file->data = response;
    file->len = len;
    file->index = len;
    file->pextension = response;
    file->flags = FS_FILE_FLAGS_HEADER_INCLUDED;
    return true;
}

static bool respond_error(struct fs_file *file, const char *status, const char *message) {
    char body[96];
    int len = snprintf(body, sizeof(body), "{\"error\":\"%s\"}", message);
    return respond(file, status, body, (size_t)len);
}

static bool respond_state(struct fs_file *file) {
    char settings[SETTINGS_JSON_MAX];
    char body[SETTINGS_JSON_MAX + STATUS_JSON_MAX];
    uint16_t vid = 0;
    uint16_t pid = 0;
    uint16_t pad_vid = 0;
    uint16_t pad_pid = 0;
    uint32_t pad_held = 0;
    bool attached = usb_host_mouse_id(&vid, &pid);
    bool pad_attached = usb_host_gamepad_id(&pad_vid, &pad_pid, &pad_held);
#ifdef LATCHLINK_WIFI
    bool usb_network = false;
    bool setup = wifi_setup_mode();
#else
    bool usb_network = true;
    bool setup = false;
#endif

    if (settings_write_json(device_config_current(), settings, sizeof(settings)) == 0) {
        return false;
    }
    int len = snprintf(body, sizeof(body),
                       "{\"version\":\"" LATCHLINK_VERSION "\",%s,\"mouse\":\"%04x:%04x\",\"attached\":%d,"
                       "\"pad\":\"%04x:%04x\",\"pad_attached\":%d,\"pad_held\":%lu,"
                       "\"setup\":%d,\"usb_network\":%d}",
                       settings, vid, pid, attached, pad_vid, pad_pid, pad_attached,
                       (unsigned long)pad_held, setup, usb_network);
    return len > 0 && (size_t)len < sizeof(body) && respond(file, "200 OK", body, (size_t)len);
}

int fs_open_custom(struct fs_file *file, const char *name) {
    if (strcmp(name, URI_STATE) == 0) {
        return respond_state(file);
    }
    if (strcmp(name, URI_INVALID) == 0) {
        return respond_error(file, "400 Bad Request", "Those values aren't valid.");
    }
    if (strcmp(name, URI_FORBIDDEN) == 0) {
        return respond_error(file, "403 Forbidden", "Use the configuration page.");
    }
    if (strcmp(name, URI_BUSY) == 0) {
        return respond_error(file, "503 Service Unavailable", "Another save is in progress.");
    }
    if (strcmp(name, URI_SAVE_FAILED) == 0) {
        return respond_error(file, "500 Internal Server Error", "Writing to flash failed.");
    }
    return 0;
}

void fs_close_custom(struct fs_file *file) {
    // Safe before the data is acknowledged: lwipopts.h makes httpd copy it.
    mem_free(file->pextension);
}

err_t httpd_post_begin(void *connection, const char *uri, const char *http_request,
                       u16_t http_request_len, int content_len, char *response_uri,
                       u16_t response_uri_len, u8_t *post_auto_wnd) {
    (void)post_auto_wnd;
#ifdef LATCHLINK_WIFI
    bool wifi = strcmp(uri, URI_WIFI) == 0;
#else
    bool wifi = false;
#endif
    const char *error = NULL;

    if (lwip_strnistr(http_request, REQUIRED_HEADER, http_request_len) == NULL) {
        error = URI_FORBIDDEN;
    } else if ((!wifi && strcmp(uri, URI_MOUSE) != 0)
               || content_len <= 0 || content_len > POST_BODY_MAX) {
        error = URI_INVALID;
    } else if (post.connection != NULL) {
        error = URI_BUSY;
    }
    if (error != NULL) {
        snprintf(response_uri, response_uri_len, "%s", error);
        return ERR_VAL;
    }

    post.connection = connection;
    post.wifi = wifi;
    post.expected = content_len;
    post.received = 0;
    return ERR_OK;
}

err_t httpd_post_receive_data(void *connection, struct pbuf *p) {
    err_t result = ERR_VAL;
    if (connection == post.connection && p->tot_len <= sizeof(post.body) - post.received) {
        post.received += pbuf_copy_partial(p, &post.body[post.received], p->tot_len, 0);
        result = ERR_OK;
    }
    pbuf_free(p);
    return result;
}

static const char *finish_post(void) {
    settings_t updated = *device_config_current();
    bool valid = post.received == (size_t)post.expected
              && (post.wifi ? settings_apply_wifi_form(&updated, post.body, post.received)
                            : settings_apply_mouse_form(&updated, post.body, post.received));
    if (!valid) {
        return URI_INVALID;
    }
    if (!device_config_update(&updated)) {
        return URI_SAVE_FAILED;
    }
#ifdef LATCHLINK_WIFI
    if (post.wifi) {
        printf("wifi: settings changed, restarting\n");
        watchdog_reboot(0, 0, RESTART_DELAY_MS);
    }
#endif
    return URI_STATE;
}

// Also called when the connection drops before the whole body has arrived.
void httpd_post_finished(void *connection, char *response_uri, u16_t response_uri_len) {
    if (connection != post.connection) {
        snprintf(response_uri, response_uri_len, "%s", URI_INVALID);
        return;
    }
    snprintf(response_uri, response_uri_len, "%s", finish_post());
    memset(&post, 0, sizeof(post)); // don't leave a password in RAM
}

void web_server_init(void) {
    httpd_init();
}
