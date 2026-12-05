// SPDX-License-Identifier: MIT
// The 200x200 status screen of the 1.54" e-ink panel, drawn with M5GFX. Hardware
// independent: the host simulation draws it into an M5Canvas.
#pragma once

#include <M5GFX.h>

#include "led_logic.h"

#define LED_SCREEN_WIDTH 200
#define LED_SCREEN_HEIGHT 200

// Draws the whole screen, black on white.
void led_screen_draw(lgfx::LovyanGFX *gfx, const led_screen_status_t *status);
