// TinyUSB host driver for Xbox 360 controllers and gamepads in XInput mode. They
// use a vendor-specific interface, not HID. TinyUSB finds the driver through
// usbh_app_driver_get_cb(). One controller at a time.
#pragma once

#include <stdbool.h>
#include <stdint.h>

// Implemented by the application, called from tuh_task(). Reports arrive only if
// the mount callback returns true.
bool xinput_host_mount_cb(uint8_t dev_addr);
void xinput_host_umount_cb(uint8_t dev_addr);
void xinput_host_report_cb(uint8_t dev_addr, const uint8_t *report, uint16_t len);
