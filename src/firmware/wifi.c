#include "wifi.h"

#include <stdio.h>

#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

#include "device_config.h"
#include "net_services.h"

#ifndef LATCHLINK_AP_PASSWORD
#define LATCHLINK_AP_PASSWORD "latchlink"
#endif
_Static_assert(sizeof(LATCHLINK_AP_PASSWORD) - 1 >= SETTINGS_PASSWORD_MIN
               && sizeof(LATCHLINK_AP_PASSWORD) - 1 <= SETTINGS_PASSWORD_MAX,
               "LATCHLINK_AP_PASSWORD must be 8 to 63 characters");

// How long to try the saved network at power-on before running the setup one.
#define FIRST_CONNECT_TIMEOUT_MS 30000
// A join that failed is retried after the first interval, one that is still in
// progress after the second. Starting a join briefly blocks the USB host too.
#define RETRY_FAILED_MS 5000
#define RETRY_STALLED_MS 15000

// cyw43_cb_tcpip_init() gives the access point this address.
static const uint8_t setup_ip[4] = {192, 168, 4, 1};

typedef enum {
    WIFI_OFF,
    WIFI_SETUP,      // running our own network
    WIFI_CONNECTING, // first attempt since power-on
    WIFI_CONNECTED,
    WIFI_LOST,       // was connected; keeps trying for good
} wifi_state_t;

static wifi_state_t state = WIFI_OFF;
static absolute_time_t first_connect_deadline;
static absolute_time_t last_join;

static struct netif *netif_for(int itf) {
    return &cyw43_state.netif[itf];
}

static void start_setup_network(void) {
    uint8_t mac[6];
    char ssid[SETTINGS_SSID_MAX + 1];
    cyw43_wifi_get_mac(&cyw43_state, CYW43_ITF_AP, mac);
    snprintf(ssid, sizeof(ssid), "LatchLink-%02X%02X", mac[4], mac[5]);

    cyw43_arch_enable_ap_mode(ssid, LATCHLINK_AP_PASSWORD, CYW43_AUTH_WPA2_AES_PSK);
    net_start_dhcp_server(netif_for(CYW43_ITF_AP), setup_ip, true);
    net_start_mdns(netif_for(CYW43_ITF_AP));

    state = WIFI_SETUP;
    printf("wifi: setup network %s at http://%s\n", ssid,
           ip4addr_ntoa(netif_ip4_addr(netif_for(CYW43_ITF_AP))));
}

static void join(void) {
    const settings_t *settings = device_config_current();
    bool open = settings->password[0] == '\0';
    int result = cyw43_arch_wifi_connect_async(settings->ssid, open ? NULL : settings->password,
                                               open ? CYW43_AUTH_OPEN : CYW43_AUTH_WPA2_AES_PSK);
    last_join = get_absolute_time();
    if (result != 0) {
        printf("wifi: join failed to start (%d)\n", result);
    }
}

bool wifi_init(void) {
    int result = cyw43_arch_init();
    if (result != 0) {
        printf("wifi: radio failed to start (%d)\n", result);
        return false;
    }
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, true);

    if (device_config_current()->ssid[0] == '\0') {
        start_setup_network();
        return true;
    }
    cyw43_arch_enable_sta_mode();
    netif_set_hostname(netif_for(CYW43_ITF_STA), NETWORK_HOSTNAME);
    printf("wifi: joining %s\n", device_config_current()->ssid);
    state = WIFI_CONNECTING;
    first_connect_deadline = make_timeout_time_ms(FIRST_CONNECT_TIMEOUT_MS);
    join();
    return true;
}

void wifi_poll(void) {
    if (state == WIFI_OFF) {
        return;
    }
    cyw43_arch_poll();
    if (state == WIFI_SETUP) {
        return;
    }

    int link = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);
    if (link == CYW43_LINK_UP) {
        if (state != WIFI_CONNECTED) {
            if (state == WIFI_CONNECTING) {
                net_start_mdns(netif_for(CYW43_ITF_STA));
            }
            state = WIFI_CONNECTED;
            printf("wifi: connected, http://%s\n",
                   ip4addr_ntoa(netif_ip4_addr(netif_for(CYW43_ITF_STA))));
        }
        return;
    }

    if (state == WIFI_CONNECTED) {
        printf("wifi: connection lost (%d)\n", link);
        state = WIFI_LOST;
    }
    if (state == WIFI_CONNECTING && time_reached(first_connect_deadline)) {
        printf("wifi: could not join (%d)\n", link);
        cyw43_arch_disable_sta_mode();
        start_setup_network();
        return;
    }
    bool in_progress = link == CYW43_LINK_JOIN || link == CYW43_LINK_NOIP;
    int64_t retry_ms = in_progress ? RETRY_STALLED_MS : RETRY_FAILED_MS;
    if (absolute_time_diff_us(last_join, get_absolute_time()) >= retry_ms * 1000) {
        join();
    }
}

bool wifi_setup_mode(void) {
    return state == WIFI_SETUP;
}
