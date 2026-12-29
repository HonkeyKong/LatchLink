// USB network adapter for the configuration page, for boards without Wi-Fi.
// Core 0 only, polled. The native USB port is either this or the mouse's host
// port, so the choice is made once, at power-on.
#pragma once

#include <stdbool.h>

// Waits briefly for a computer on the USB port. If there is one, starts the
// network and returns true; it then owns the port until power-off. Otherwise
// returns false with the port free for host mode.
bool usb_network_init(void);
void usb_network_poll(void);
