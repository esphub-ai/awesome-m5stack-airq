// SPDX-License-Identifier: MIT
#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Screen, LED and button hardware. Call first so the LED is dark during start-up.
void led_web_hardware_init(void);
// Restores the saved settings, then starts the screen, the LED and button task, the
// web server on port 80, the led command and EspHub messages. Needs eh_agent_start().
esp_err_t led_web_start(void);

#ifdef __cplusplus
}
#endif
