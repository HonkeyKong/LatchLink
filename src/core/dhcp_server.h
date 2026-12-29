// Just enough DHCP (RFC 2131) to give addresses to the devices on the setup
// network or the USB network. Platform independent; firmware/net_services.c does
// the UDP.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DHCP_SERVER_PORT 67
#define DHCP_CLIENT_PORT 68
#define DHCP_REPLY_SIZE 300 // the BOOTP minimum, which some clients insist on

#define DHCP_LEASES 8
#define DHCP_FIRST_HOST 16 // last octet of the first lease

typedef struct {
    uint8_t server_ip[4];         // also the /24 the leases come from
    bool offer_gateway;           // name the server as router and DNS
    uint8_t macs[DHCP_LEASES][6]; // all zero = never used
    uint8_t next;                 // the lease to recycle when all are taken
} dhcp_server_t;

void dhcp_server_init(dhcp_server_t *server, const uint8_t server_ip[4], bool offer_gateway);

// Returns the length of the reply to broadcast, or 0 for no reply.
size_t dhcp_server_handle(dhcp_server_t *server, const uint8_t *request, size_t len,
                          uint8_t reply[DHCP_REPLY_SIZE]);
