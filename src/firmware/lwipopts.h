// lwIP configuration for the web server, mDNS and DHCP, polled from the main loop.
#pragma once

#define NO_SYS 1
#define LWIP_SOCKET 0
#define LWIP_NETCONN 0
#ifdef LATCHLINK_USB_NETWORK
// Wi-Fi builds get these hooks from the SDK. Nothing here runs in an interrupt.
#define SYS_LIGHTWEIGHT_PROT 0
#endif

// Every lwIP call comes from the main loop, so the C library's heap is safe.
#define MEM_LIBC_MALLOC 1
#define MEM_ALIGNMENT 4
#define MEMP_NUM_TCP_PCB 8
#define MEMP_NUM_TCP_SEG 32
#define MEMP_NUM_SYS_TIMEOUT (LWIP_NUM_SYS_TIMEOUT_INTERNAL + 4) // mDNS
#define PBUF_POOL_SIZE 16

#define LWIP_IPV4 1
#define LWIP_DHCP 1
#define LWIP_DNS 0
#define DHCP_DOES_ARP_CHECK 0
#define LWIP_DHCP_DOES_ACD_CHECK 0
#define LWIP_NETIF_HOSTNAME 1
#define LWIP_NETIF_TX_SINGLE_PBUF 1

#define TCP_MSS 1460
#define TCP_WND (4 * TCP_MSS)
#define TCP_SND_BUF (4 * TCP_MSS)
#define TCP_SND_QUEUELEN 16

#define LWIP_IGMP 1
#define LWIP_MDNS_RESPONDER 1
#define LWIP_NUM_NETIF_CLIENT_DATA 1
#define LWIP_NETIF_EXT_STATUS_CALLBACK 1
#define MDNS_RESP_USENETIF_EXTCALLBACK 1

#define LWIP_HTTPD_SUPPORT_POST 1
#define LWIP_HTTPD_SUPPORT_V09 0
#define LWIP_HTTPD_CUSTOM_FILES 1
#define LWIP_HTTPD_FILE_EXTENSION 1
#define HTTPD_FSDATA_FILE "pico_fsdata.inc"
#define HTTPD_SERVER_AGENT "LatchLink"
// Browser headers can exceed the default of 1023 bytes, which httpd rejects.
#define LWIP_HTTPD_MAX_REQ_LENGTH 2048
// httpd sends file data without copying it, which suits the built-in page but
// not web_server.c's responses: they are freed before TCP is done with them.
#define HTTP_IS_DATA_VOLATILE(hs)                                               \
    (((hs)->handle != NULL && ((hs)->handle->flags & FS_FILE_FLAGS_CUSTOM) != 0) \
         ? TCP_WRITE_FLAG_COPY : 0)
