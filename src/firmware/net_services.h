// Services shared by the Wi-Fi and USB networks. Core 0 only, polled.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lwip/netif.h"

#define NETWORK_HOSTNAME "latchlink" // reachable as latchlink.local

// Call each at most once. Failures are logged; the page still works by address,
// or without DHCP from a computer with a fixed one.
void net_start_dhcp_server(struct netif *netif, const uint8_t server_ip[4], bool offer_gateway);
void net_start_mdns(struct netif *netif);
