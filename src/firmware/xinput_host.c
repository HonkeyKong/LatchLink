#include "xinput_host.h"

#include <stdio.h>
#include <string.h>

#include "tusb.h"
#include "host/usbh.h"
#include "host/usbh_pvt.h"

#define XINPUT_SUBCLASS 0x5d
#define XINPUT_PROTOCOL_WIRED 0x01
// Xbox One and Series controllers speak a different protocol, GIP.
#define GIP_SUBCLASS 0x47
#define GIP_PROTOCOL 0xd0

#define PACKET_MAX 32

static struct {
    uint8_t dev_addr; // 0 = none
    uint8_t itf_num;
    uint8_t ep_in;
    uint8_t ep_out;
    uint16_t in_size;
} pad;

CFG_TUH_MEM_SECTION static struct {
    TUH_EPBUF_DEF(in, PACKET_MAX);
    TUH_EPBUF_DEF(out, PACKET_MAX);
} buffers;

static bool driver_init(void) {
    memset(&pad, 0, sizeof(pad));
    return true;
}

static bool driver_deinit(void) {
    return true;
}

static bool driver_open(uint8_t rhport, uint8_t dev_addr, tusb_desc_interface_t const *itf,
                        uint16_t max_len) {
    (void)rhport;
    if (itf->bInterfaceClass != TUSB_CLASS_VENDOR_SPECIFIC) {
        return false;
    }
    if (itf->bInterfaceSubClass == GIP_SUBCLASS && itf->bInterfaceProtocol == GIP_PROTOCOL
        && itf->bInterfaceNumber == 0) {
        printf("xinput: Xbox One and Series controllers aren't supported\n");
        return false;
    }
    if (itf->bInterfaceSubClass != XINPUT_SUBCLASS
        || itf->bInterfaceProtocol != XINPUT_PROTOCOL_WIRED || pad.dev_addr != 0) {
        return false;
    }

    // A vendor descriptor sits between the interface and its endpoints.
    uint8_t ep_in = 0;
    uint8_t ep_out = 0;
    uint16_t in_size = 0;
    const uint8_t *end = (const uint8_t *)itf + max_len;
    const uint8_t *desc = tu_desc_next(itf);
    while (end - desc >= 2 && tu_desc_len(desc) >= 2 && tu_desc_len(desc) <= end - desc) {
        if (tu_desc_type(desc) == TUSB_DESC_ENDPOINT
            && tu_desc_len(desc) >= sizeof(tusb_desc_endpoint_t)) {
            tusb_desc_endpoint_t const *endpoint = (tusb_desc_endpoint_t const *)desc;
            bool in = tu_edpt_dir(endpoint->bEndpointAddress) == TUSB_DIR_IN;
            uint16_t size = tu_edpt_packet_size(endpoint);
            if (size <= PACKET_MAX && (in ? ep_in : ep_out) == 0) {
                if (!tuh_edpt_open(dev_addr, endpoint)) {
                    return false;
                }
                if (in) {
                    ep_in = endpoint->bEndpointAddress;
                    in_size = size;
                } else {
                    ep_out = endpoint->bEndpointAddress;
                }
            }
        }
        desc = tu_desc_next(desc);
    }
    if (ep_in == 0) {
        return false;
    }

    pad.dev_addr = dev_addr;
    pad.itf_num = itf->bInterfaceNumber;
    pad.ep_in = ep_in;
    pad.ep_out = ep_out;
    pad.in_size = in_size;
    return true;
}

static void receive(void) {
    if (usbh_edpt_claim(pad.dev_addr, pad.ep_in)
        && !usbh_edpt_xfer(pad.dev_addr, pad.ep_in, buffers.in, pad.in_size)) {
        usbh_edpt_release(pad.dev_addr, pad.ep_in);
    }
}

// Stops the blinking and lights the first quarter of the ring. Cosmetic, so a
// controller that refuses it is fine.
static void light_player_one(void) {
    static const uint8_t command[] = {0x01, 0x03, 0x06};
    if (pad.ep_out == 0 || !usbh_edpt_claim(pad.dev_addr, pad.ep_out)) {
        return;
    }
    memcpy(buffers.out, command, sizeof(command));
    if (!usbh_edpt_xfer(pad.dev_addr, pad.ep_out, buffers.out, sizeof(command))) {
        usbh_edpt_release(pad.dev_addr, pad.ep_out);
    }
}

static bool driver_set_config(uint8_t dev_addr, uint8_t itf_num) {
    if (dev_addr != pad.dev_addr || itf_num != pad.itf_num) {
        return false;
    }
    // Linux's xpad driver first sends a vendor control request that a few
    // third-party controllers wait for. It isn't sent here: control packets can be
    // 8 bytes, and TinyUSB 0.18's RP2040 driver then queues two buffers and may
    // not recover if the controller refuses the request or answers it briefly.
    if (xinput_host_mount_cb(dev_addr)) {
        receive();
        light_player_one();
    }
    usbh_driver_set_config_complete(dev_addr, itf_num);
    return true;
}

static bool driver_xfer(uint8_t dev_addr, uint8_t ep_addr, xfer_result_t result, uint32_t len) {
    if (dev_addr != pad.dev_addr) {
        return false;
    }
    if (ep_addr == pad.ep_in) {
        if (result == XFER_RESULT_SUCCESS) {
            xinput_host_report_cb(dev_addr, buffers.in, (uint16_t)len);
        }
        receive();
    }
    return true;
}

// Called for every device that goes away.
static void driver_close(uint8_t dev_addr) {
    if (pad.dev_addr != 0 && dev_addr == pad.dev_addr) {
        xinput_host_umount_cb(dev_addr);
        memset(&pad, 0, sizeof(pad));
    }
}

usbh_class_driver_t const *usbh_app_driver_get_cb(uint8_t *driver_count) {
    static usbh_class_driver_t const driver = {
        .name = "XINPUT",
        .init = driver_init,
        .deinit = driver_deinit,
        .open = driver_open,
        .set_config = driver_set_config,
        .xfer_cb = driver_xfer,
        .close = driver_close,
    };
    *driver_count = 1;
    return &driver;
}
