#include "net_services.h"

#include <stdio.h>

#include "lwip/apps/mdns.h"
#include "lwip/udp.h"

#include "dhcp_server.h"

static dhcp_server_t dhcp_server;

static void dhcp_received(void *arg, struct udp_pcb *pcb, struct pbuf *p,
                          const ip_addr_t *addr, u16_t port) {
    struct netif *netif = arg;
    (void)addr;
    (void)port;
    static uint8_t request[576]; // the largest message a client may send unasked
    static uint8_t reply[DHCP_REPLY_SIZE];

    size_t len = pbuf_copy_partial(p, request, sizeof(request), 0);
    pbuf_free(p);
    size_t reply_len = dhcp_server_handle(&dhcp_server, request, len, reply);
    if (reply_len == 0) {
        return;
    }
    struct pbuf *out = pbuf_alloc(PBUF_TRANSPORT, (u16_t)reply_len, PBUF_RAM);
    if (out == NULL) {
        return; // the client asks again
    }
    pbuf_take(out, reply, (u16_t)reply_len);
    udp_sendto_if(pcb, out, IP_ADDR_BROADCAST, DHCP_CLIENT_PORT, netif);
    pbuf_free(out);
}

void net_start_dhcp_server(struct netif *netif, const uint8_t server_ip[4], bool offer_gateway) {
    dhcp_server_init(&dhcp_server, server_ip, offer_gateway);
    struct udp_pcb *pcb = udp_new();
    if (pcb == NULL || udp_bind(pcb, IP_ANY_TYPE, DHCP_SERVER_PORT) != ERR_OK) {
        printf("network: DHCP server failed to start\n");
        return;
    }
    udp_recv(pcb, dhcp_received, netif);
}

void net_start_mdns(struct netif *netif) {
    mdns_resp_init();
    if (mdns_resp_add_netif(netif, NETWORK_HOSTNAME) != ERR_OK) {
        printf("network: mDNS failed, use the IP address\n");
    }
}
