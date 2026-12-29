// Descriptors for the USB network adapter, a CDC NCM function. Linux, macOS and
// Windows 11 recognize the class; the Microsoft OS 2.0 descriptors name the
// driver for Windows 10.
#include <string.h>

#include "pico/unique_id.h"
#include "tusb.h"

// pid.codes' ID for private testing. It must be replaced before distribution.
#define USB_VID 0x1209
#define USB_PID 0x0001

#define EP_NOTIFICATION 0x81
#define EP_DATA_OUT 0x02
#define EP_DATA_IN 0x82
#define NOTIFICATION_SIZE 64
#define MAX_CURRENT_MA 100

#define CONFIG_LEN (TUD_CONFIG_DESC_LEN + TUD_CDC_NCM_DESC_LEN)

enum {
    STRING_LANGUAGE,
    STRING_MANUFACTURER,
    STRING_PRODUCT,
    STRING_SERIAL,
    STRING_MAC,
};

enum {
    INTERFACE_CONTROL,
    INTERFACE_DATA,
    INTERFACE_COUNT,
};

static const tusb_desc_device_t device_descriptor = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0201, // the first version with BOS descriptors
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = USB_VID,
    .idProduct = USB_PID,
    .bcdDevice = 0x0100,
    .iManufacturer = STRING_MANUFACTURER,
    .iProduct = STRING_PRODUCT,
    .iSerialNumber = STRING_SERIAL,
    .bNumConfigurations = 1,
};

static const uint8_t config_descriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1, INTERFACE_COUNT, 0, CONFIG_LEN, 0, MAX_CURRENT_MA),
    TUD_CDC_NCM_DESCRIPTOR(INTERFACE_CONTROL, STRING_PRODUCT, STRING_MAC, EP_NOTIFICATION,
                           NOTIFICATION_SIZE, EP_DATA_OUT, EP_DATA_IN,
                           CFG_TUD_NET_ENDPOINT_SIZE, CFG_TUD_NET_MTU),
};

#define MS_VENDOR_REQUEST 1
#define MS_DESCRIPTOR_INDEX 7
#define MS_COMPATIBLE_ID_LEN 20
#define MS_FUNCTION_LEN (8 + MS_COMPATIBLE_ID_LEN)
#define MS_CONFIG_LEN (8 + MS_FUNCTION_LEN)
#define MS_SET_LEN (10 + MS_CONFIG_LEN)
#define MS_WINDOWS_8_1 0x06030000

static const uint8_t bos_descriptor[] = {
    TUD_BOS_DESCRIPTOR(TUD_BOS_DESC_LEN + TUD_BOS_MICROSOFT_OS_DESC_LEN, 1),
    TUD_BOS_MS_OS_20_DESCRIPTOR(MS_SET_LEN, MS_VENDOR_REQUEST),
};

static const uint8_t ms_os_descriptor[] = {
    U16_TO_U8S_LE(10), U16_TO_U8S_LE(MS_OS_20_SET_HEADER_DESCRIPTOR),
    U32_TO_U8S_LE(MS_WINDOWS_8_1), U16_TO_U8S_LE(MS_SET_LEN),
    U16_TO_U8S_LE(8), U16_TO_U8S_LE(MS_OS_20_SUBSET_HEADER_CONFIGURATION),
    0, 0, U16_TO_U8S_LE(MS_CONFIG_LEN),
    U16_TO_U8S_LE(8), U16_TO_U8S_LE(MS_OS_20_SUBSET_HEADER_FUNCTION),
    INTERFACE_CONTROL, 0, U16_TO_U8S_LE(MS_FUNCTION_LEN),
    U16_TO_U8S_LE(MS_COMPATIBLE_ID_LEN), U16_TO_U8S_LE(MS_OS_20_FEATURE_COMPATBLE_ID),
    'W', 'I', 'N', 'N', 'C', 'M', 0, 0, // compatible ID
    0, 0, 0, 0, 0, 0, 0, 0,             // no sub-compatible ID
};
_Static_assert(sizeof(ms_os_descriptor) == MS_SET_LEN, "wrong Microsoft OS descriptor length");

const uint8_t *tud_descriptor_device_cb(void) {
    return (const uint8_t *)&device_descriptor;
}

const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return config_descriptor;
}

const uint8_t *tud_descriptor_bos_cb(void) {
    return bos_descriptor;
}

bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage, const tusb_control_request_t *request) {
    if (stage != CONTROL_STAGE_SETUP) {
        return true;
    }
    if (request->bmRequestType_bit.type != TUSB_REQ_TYPE_VENDOR
        || request->bRequest != MS_VENDOR_REQUEST || request->wIndex != MS_DESCRIPTOR_INDEX) {
        return false;
    }
    return tud_control_xfer(rhport, request, (void *)(uintptr_t)ms_os_descriptor,
                            sizeof(ms_os_descriptor));
}

static void write_hex(char *out, const uint8_t *data, size_t len) {
    static const char digits[] = "0123456789ABCDEF";
    for (size_t i = 0; i < len; i++) {
        *out++ = digits[data[i] >> 4];
        *out++ = digits[data[i] & 0xf];
    }
    *out = '\0';
}

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    static uint16_t descriptor[1 + 2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES];
    char text[TU_ARRAY_SIZE(descriptor)];
    size_t len = 0;

    switch (index) {
        case STRING_LANGUAGE:
            descriptor[1] = 0x0409; // US English
            len = 1;
            break;
        case STRING_MANUFACTURER:
        case STRING_PRODUCT:
            strcpy(text, "LatchLink");
            break;
        case STRING_SERIAL:
            pico_get_unique_board_id_string(text, sizeof(text));
            break;
        case STRING_MAC:
            write_hex(text, tud_network_mac_address, sizeof(tud_network_mac_address));
            break;
        default:
            return NULL;
    }
    if (index != STRING_LANGUAGE) {
        len = strlen(text);
        for (size_t i = 0; i < len; i++) {
            descriptor[1 + i] = (uint8_t)text[i];
        }
    }
    descriptor[0] = (uint16_t)(TUSB_DESC_STRING << 8 | (2 * len + 2));
    return descriptor;
}
