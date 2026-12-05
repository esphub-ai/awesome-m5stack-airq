// SPDX-License-Identifier: MIT
// M5Stack Air Quality hardware (docs.m5stack.com/en/core/Air_Quality_v1.1 and the
// M5Unified board table): the Stamp-S3A's WS2812B-2020 RGB LED on GPIO21, its LED
// power switch on GPIO38, buttons A (GPIO0) and B (GPIO8), and the 1.54" 200x200
// e-ink panel driven by M5GFX.
#pragma once

#include <stdbool.h>

#include "led_logic.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BOARD_NAME "AirQ"
#define PIN_LED_POWER 38
#define PIN_BTN_A 0
#define PIN_BTN_B 8

// Power hold, display, LED and buttons. Leaves the LED dark.
void led_board_init(void);
void led_board_led_write(led_rgb_t color);
bool led_board_button_a(void);
bool led_board_button_b(void);

typedef void (*led_screen_reader_t)(led_screen_status_t *status);
// Starts the task that keeps the e-ink screen in step with read() (see led_screen_policy_t).
bool led_board_start_screen(led_screen_reader_t read);

#ifdef __cplusplus
}
#endif
