#include "dhcp_server.h"

#include <string.h>

// Fixed BOOTP header offsets.
#define OFFSET_OP 0
#define OFFSET_HTYPE 1
#define OFFSET_HLEN 2
#define OFFSET_XID 4
#define OFFSET_FLAGS 10
#define OFFSET_CIADDR 12
#define OFFSET_YIADDR 16
#define OFFSET_GIADDR 24
#define OFFSET_CHADDR 28
#define OFFSET_COOKIE 236
#define OFFSET_OPTIONS 240

#define OP_REQUEST 1
#define OP_REPLY 2
#define HTYPE_ETHERNET 1
#define MAC_LEN 6

#define OPTION_PAD 0
#define OPTION_SUBNET 1
#define OPTION_ROUTER 3
#define OPTION_DNS 6
#define OPTION_REQUESTED_IP 50
#define OPTION_LEASE_TIME 51
#define OPTION_MESSAGE_TYPE 53
#define OPTION_SERVER_ID 54
#define OPTION_END 255

#define DHCP_DISCOVER 1
#define DHCP_OFFER 2
#define DHCP_REQUEST 3
#define DHCP_ACK 5
#define DHCP_NAK 6

static const uint8_t magic_cookie[4] = {99, 130, 83, 99};
static const uint8_t subnet_mask[4] = {255, 255, 255, 0};
static const uint8_t lease_time[4] = {0, 1, 0x51, 0x80}; // 24 hours

void dhcp_server_init(dhcp_server_t *server, const uint8_t server_ip[4], bool offer_gateway) {
    memset(server, 0, sizeof(*server));
    memcpy(server->server_ip, server_ip, 4);
    server->offer_gateway = offer_gateway;
}

// Find a `len`-byte option. Returns NULL if it's missing or malformed.
static const uint8_t *find_option(const uint8_t *request, size_t request_len,
                                  uint8_t code, uint8_t len) {
    size_t i = OFFSET_OPTIONS;
    while (i < request_len && request[i] != OPTION_END) {
        if (request[i] == OPTION_PAD) {
            i++;
            continue;
        }
        if (request_len - i < 2 || request_len - i - 2 < request[i + 1]) {
            return NULL;
        }
        if (request[i] == code) {
            return request[i + 1] == len ? &request[i + 2] : NULL;
        }
        i += 2u + request[i + 1];
    }
    return NULL;
}

static uint8_t lease_for(dhcp_server_t *server, const uint8_t *mac) {
    static const uint8_t unused[MAC_LEN];
    for (uint8_t i = 0; i < DHCP_LEASES; i++) {
        if (memcmp(server->macs[i], mac, MAC_LEN) == 0) {
            return i;
        }
    }
    for (uint8_t i = 0; i < DHCP_LEASES; i++) {
        if (memcmp(server->macs[i], unused, MAC_LEN) == 0) {
            memcpy(server->macs[i], mac, MAC_LEN);
            return i;
        }
    }
    uint8_t recycled = server->next;
    server->next = (uint8_t)((recycled + 1) % DHCP_LEASES);
    memcpy(server->macs[recycled], mac, MAC_LEN);
    return recycled;
}

static uint8_t *put_option(uint8_t *out, uint8_t code, const uint8_t *data, uint8_t len) {
    *out++ = code;
    *out++ = len;
    memcpy(out, data, len);
    return out + len;
}

size_t dhcp_server_handle(dhcp_server_t *server, const uint8_t *request, size_t len,
                          uint8_t reply[DHCP_REPLY_SIZE]) {
    if (len < OFFSET_OPTIONS || request[OFFSET_OP] != OP_REQUEST
        || request[OFFSET_HTYPE] != HTYPE_ETHERNET || request[OFFSET_HLEN] != MAC_LEN
        || memcmp(&request[OFFSET_COOKIE], magic_cookie, sizeof(magic_cookie)) != 0) {
        return 0;
    }
    const uint8_t *type = find_option(request, len, OPTION_MESSAGE_TYPE, 1);
    if (type == NULL || (*type != DHCP_DISCOVER && *type != DHCP_REQUEST)) {
        return 0;
    }
    const uint8_t *server_id = find_option(request, len, OPTION_SERVER_ID, 4);
    if (server_id != NULL && memcmp(server_id, server->server_ip, 4) != 0) {
        return 0; // the client picked another server
    }

    uint8_t address[4];
    memcpy(address, server->server_ip, 4);
    address[3] = (uint8_t)(DHCP_FIRST_HOST + lease_for(server, &request[OFFSET_CHADDR]));

    uint8_t reply_type = DHCP_OFFER;
    if (*type == DHCP_REQUEST) {
        // A renewing client puts its address in ciaddr instead of the option.
        const uint8_t *wanted = find_option(request, len, OPTION_REQUESTED_IP, 4);
        if (wanted == NULL) {
            wanted = &request[OFFSET_CIADDR];
        }
        reply_type = memcmp(wanted, address, 4) == 0 ? DHCP_ACK : DHCP_NAK;
    }

    memset(reply, 0, DHCP_REPLY_SIZE);
    reply[OFFSET_OP] = OP_REPLY;
    reply[OFFSET_HTYPE] = HTYPE_ETHERNET;
    reply[OFFSET_HLEN] = MAC_LEN;
    memcpy(&reply[OFFSET_XID], &request[OFFSET_XID], 4);
    memcpy(&reply[OFFSET_FLAGS], &request[OFFSET_FLAGS], 2);
    memcpy(&reply[OFFSET_GIADDR], &request[OFFSET_GIADDR], 4);
    memcpy(&reply[OFFSET_CHADDR], &request[OFFSET_CHADDR], 16);
    memcpy(&reply[OFFSET_COOKIE], magic_cookie, sizeof(magic_cookie));

    uint8_t *option = &reply[OFFSET_OPTIONS];
    option = put_option(option, OPTION_MESSAGE_TYPE, &reply_type, 1);
    option = put_option(option, OPTION_SERVER_ID, server->server_ip, 4);
    if (reply_type != DHCP_NAK) {
        memcpy(&reply[OFFSET_YIADDR], address, 4);
        option = put_option(option, OPTION_LEASE_TIME, lease_time, 4);
        option = put_option(option, OPTION_SUBNET, subnet_mask, 4);
        // There is no route or name service here, but Android drops a Wi-Fi
        // network whose lease lacks either. A computer on the USB network has
        // another connection, which either option could take over.
        if (server->offer_gateway) {
            option = put_option(option, OPTION_ROUTER, server->server_ip, 4);
            option = put_option(option, OPTION_DNS, server->server_ip, 4);
        }
    }
    *option = OPTION_END;
    return DHCP_REPLY_SIZE;
}
