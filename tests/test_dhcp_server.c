#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "dhcp_server.h"

#define OPTIONS 240
#define DISCOVER 1
#define OFFER 2
#define REQUEST 3
#define ACK 5
#define NAK 6

static const uint8_t server_ip[4] = {192, 168, 4, 1};
static dhcp_server_t server;
static uint8_t reply[DHCP_REPLY_SIZE];

typedef struct {
    uint8_t data[300];
    size_t len;
} packet_t;

static packet_t make_packet(uint8_t mac_tail, uint8_t type) {
    packet_t p = { .len = OPTIONS };
    p.data[0] = 1;
    p.data[1] = 1;
    p.data[2] = 6;
    memcpy(&p.data[4], "\x12\x34\x56\x78", 4);
    p.data[28] = 0x02;
    p.data[33] = mac_tail;
    memcpy(&p.data[236], "\x63\x82\x53\x63", 4);
    memcpy(&p.data[p.len], (uint8_t[]){0, 53, 1, type}, 4); // with a pad option
    p.len += 4;
    return p;
}

static void add_ip_option(packet_t *p, uint8_t code, uint8_t subnet, uint8_t host) {
    memcpy(&p->data[p->len], (uint8_t[]){code, 4, 192, 168, subnet, host}, 6);
    p->len += 6;
}

// Copies into an exact-size heap block so the sanitizer sees any overread.
static size_t handle(const packet_t *p) {
    uint8_t *exact = malloc(p->len);
    memcpy(exact, p->data, p->len);
    size_t len = dhcp_server_handle(&server, exact, p->len, reply);
    free(exact);
    return len;
}

static const uint8_t *reply_option(uint8_t code) {
    for (size_t i = OPTIONS; reply[i] != 255; i += 2u + reply[i + 1]) {
        if (reply[i] == code) {
            return &reply[i + 2];
        }
    }
    return NULL;
}

static void test_offer_and_ack(void) {
    dhcp_server_init(&server, server_ip, true);
    packet_t p = make_packet(1, DISCOVER);
    p.data[p.len++] = 255;
    CHECK_EQ(handle(&p), DHCP_REPLY_SIZE);
    CHECK_EQ(reply[0], 2);
    CHECK(memcmp(&reply[4], "\x12\x34\x56\x78", 4) == 0);
    CHECK_EQ(reply[33], 1);
    CHECK(memcmp(&reply[16], (uint8_t[]){192, 168, 4, 16}, 4) == 0);
    CHECK_EQ(*reply_option(53), OFFER);
    CHECK(memcmp(reply_option(54), server_ip, 4) == 0);
    CHECK(memcmp(reply_option(1), (uint8_t[]){255, 255, 255, 0}, 4) == 0);
    CHECK(memcmp(reply_option(3), server_ip, 4) == 0);
    CHECK(memcmp(reply_option(6), server_ip, 4) == 0);
    CHECK(memcmp(reply_option(51), (uint8_t[]){0, 1, 0x51, 0x80}, 4) == 0);

    p = make_packet(1, REQUEST);
    add_ip_option(&p, 50, 4, 16);
    add_ip_option(&p, 54, 4, 1);
    CHECK_EQ(handle(&p), DHCP_REPLY_SIZE);
    CHECK_EQ(*reply_option(53), ACK);
    CHECK_EQ(reply[19], 16);

    p = make_packet(1, REQUEST); // renewal: address in ciaddr
    memcpy(&p.data[12], (uint8_t[]){192, 168, 4, 16}, 4);
    CHECK_EQ(handle(&p), DHCP_REPLY_SIZE);
    CHECK_EQ(*reply_option(53), ACK);
}

static void test_no_gateway(void) {
    dhcp_server_init(&server, server_ip, false);
    packet_t p = make_packet(1, DISCOVER);
    CHECK_EQ(handle(&p), DHCP_REPLY_SIZE);
    CHECK_EQ(*reply_option(53), OFFER);
    CHECK(memcmp(reply_option(1), (uint8_t[]){255, 255, 255, 0}, 4) == 0);
    CHECK(reply_option(3) == NULL);
    CHECK(reply_option(6) == NULL);
}

static void test_nak_for_foreign_address(void) {
    dhcp_server_init(&server, server_ip, true);
    packet_t p = make_packet(1, REQUEST);
    add_ip_option(&p, 50, 1, 16); // still holding a lease from another network
    CHECK_EQ(handle(&p), DHCP_REPLY_SIZE);
    CHECK_EQ(*reply_option(53), NAK);
    CHECK_EQ(reply[16], 0);
}

static void test_leases(void) {
    dhcp_server_init(&server, server_ip, true);
    for (uint8_t i = 0; i < DHCP_LEASES; i++) {
        packet_t p = make_packet((uint8_t)(i + 1), DISCOVER);
        CHECK(handle(&p) != 0);
        CHECK_EQ(reply[19], DHCP_FIRST_HOST + i);
    }
    packet_t p = make_packet(3, DISCOVER); // a known client keeps its address
    CHECK(handle(&p) != 0);
    CHECK_EQ(reply[19], DHCP_FIRST_HOST + 2);
    p = make_packet(100, DISCOVER); // full: recycle from the first
    CHECK(handle(&p) != 0);
    CHECK_EQ(reply[19], DHCP_FIRST_HOST);
}

static void test_ignored(void) {
    dhcp_server_init(&server, server_ip, true);
    packet_t p = make_packet(1, REQUEST);
    add_ip_option(&p, 54, 4, 2); // meant for another server
    CHECK_EQ(handle(&p), 0);

    p = make_packet(1, 7); // release
    CHECK_EQ(handle(&p), 0);
    p = make_packet(1, DISCOVER);
    p.data[0] = 2;
    CHECK_EQ(handle(&p), 0);
    p = make_packet(1, DISCOVER);
    p.data[236] = 0;
    CHECK_EQ(handle(&p), 0);

    p = make_packet(1, DISCOVER);
    p.data[242] = 200; // the option claims more than the packet holds
    CHECK_EQ(handle(&p), 0);
    p = make_packet(1, DISCOVER);
    for (p.len = 1; p.len < OPTIONS + 4; p.len++) {
        CHECK_EQ(handle(&p), 0);
    }
}

int main(void) {
    test_offer_and_ack();
    test_no_gateway();
    test_nak_for_foreign_address();
    test_leases();
    test_ignored();
    return CHECK_RESULT();
}
