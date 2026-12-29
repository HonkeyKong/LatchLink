#include "usb_network.h"

#include <stdio.h>
#include <string.h>

#include "lwip/etharp.h"
#include "lwip/init.h"
#include "lwip/timeouts.h"
#include "netif/ethernet.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "tusb.h"

#include "net_services.h"

#define USB_DEVICE_RHPORT 0
// Long enough for a computer to notice the device and ask for its descriptor.
// A mouse works only after this has passed.
#define COMPUTER_TIMEOUT_MS 2000
#define ETHERNET_MTU 1500

static const uint8_t usb_ip[4] = {192, 168, 7, 1};
static struct netif usb_netif;

// The computer's end of the link, which reads it from a string descriptor. Ours
// differs in the last bit.
uint8_t tud_network_mac_address[6];

u32_t sys_now(void) {
    return to_ms_since_boot(get_absolute_time());
}

static void make_mac_address(void) {
    pico_unique_board_id_t id;
    pico_get_unique_board_id(&id);
    memcpy(tud_network_mac_address, &id.id[PICO_UNIQUE_BOARD_ID_SIZE_BYTES - 6], 6);
    // Unicast and locally administered.
    tud_network_mac_address[0] = (uint8_t)((tud_network_mac_address[0] & 0xfc) | 0x02);
}

void tud_network_init_cb(void) {
}

// The driver delivers the next frame only once asked to, even after true.
bool tud_network_recv_cb(const uint8_t *src, uint16_t size) {
    struct pbuf *p = pbuf_alloc(PBUF_RAW, size, PBUF_POOL);
    if (p != NULL) {
        pbuf_take(p, src, size);
        if (usb_netif.input(p, &usb_netif) != ERR_OK) {
            pbuf_free(p);
        }
    }
    tud_network_recv_renew();
    return true;
}

uint16_t tud_network_xmit_cb(uint8_t *dst, void *ref, uint16_t arg) {
    (void)arg;
    const struct pbuf *p = ref;
    return pbuf_copy_partial(p, dst, p->tot_len, 0);
}

// Copies the frame. When every buffer is in use, TCP sends it again later.
static err_t link_output(struct netif *netif, struct pbuf *p) {
    (void)netif;
    if (!tud_ready()) {
        return ERR_CONN;
    }
    if (!tud_network_can_xmit(p->tot_len)) {
        return ERR_MEM;
    }
    tud_network_xmit(p, 0);
    return ERR_OK;
}

static err_t netif_setup(struct netif *netif) {
    netif->name[0] = 'u';
    netif->name[1] = 's';
    netif->mtu = ETHERNET_MTU;
    netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_ETHERNET | NETIF_FLAG_IGMP;
    netif->output = etharp_output;
    netif->linkoutput = link_output;
    netif->hwaddr_len = ETH_HWADDR_LEN;
    memcpy(netif->hwaddr, tud_network_mac_address, ETH_HWADDR_LEN);
    netif->hwaddr[ETH_HWADDR_LEN - 1] ^= 1;
    return ERR_OK;
}

// Only a computer sends requests. A mouse or an empty port never does.
static bool computer_attached(void) {
    absolute_time_t deadline = make_timeout_time_ms(COMPUTER_TIMEOUT_MS);
    while (!time_reached(deadline)) {
        tud_task();
        if (tud_connected()) {
            return true;
        }
    }
    return false;
}

bool usb_network_init(void) {
    make_mac_address();
    const tusb_rhport_init_t device = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL};
    if (!tusb_init(USB_DEVICE_RHPORT, &device)) {
        printf("usb network: failed to start\n");
        tud_deinit(USB_DEVICE_RHPORT);
        return false;
    }
    if (!computer_attached()) {
        tud_deinit(USB_DEVICE_RHPORT);
        return false;
    }

    // No frame arrives before the next tud_task(), so this isn't too late.
    lwip_init();
    ip4_addr_t address;
    ip4_addr_t netmask;
    IP4_ADDR(&address, usb_ip[0], usb_ip[1], usb_ip[2], usb_ip[3]);
    IP4_ADDR(&netmask, 255, 255, 255, 0);
    netif_add(&usb_netif, &address, &netmask, IP4_ADDR_ANY4, NULL, netif_setup, ethernet_input);
    netif_set_default(&usb_netif);
    netif_set_up(&usb_netif);
    net_start_dhcp_server(&usb_netif, usb_ip, false);
    net_start_mdns(&usb_netif);
    printf("usb network: computer found, http://%s\n", ip4addr_ntoa(netif_ip4_addr(&usb_netif)));
    return true;
}

void usb_network_poll(void) {
    tud_task();
    // Going up makes mDNS announce the name again.
    if (tud_ready()) {
        netif_set_link_up(&usb_netif);
    } else {
        netif_set_link_down(&usb_netif);
    }
    sys_check_timeouts();
}
