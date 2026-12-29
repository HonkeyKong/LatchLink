// Wi-Fi connection and the setup network. Core 0 only, polled.
#pragma once

#include <stdbool.h>

// Join the saved network, or run the setup network if there is none. Blocks
// while the radio firmware loads. Returns false if the radio doesn't start.
bool wifi_init(void);
void wifi_poll(void);

bool wifi_setup_mode(void);
