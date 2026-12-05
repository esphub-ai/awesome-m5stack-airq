// SPDX-License-Identifier: MIT
// Hardware-independent part of AirQ LED Web: LED effects, the button state machine,
// the JSON state API and the e-ink refresh policy. The host simulation compiles this
// file unchanged.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LED_EFFECT_RAINBOW,
    LED_EFFECT_BREATHE,
    LED_EFFECT_SOLID,
    LED_EFFECT_BLINK,
    LED_EFFECT_CANDLE,
    LED_EFFECT_OFF,
    LED_EFFECT_COUNT,
} led_effect_t;

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} led_rgb_t;

// What the user chooses. Brightness is a percentage.
typedef struct {
    led_effect_t effect;
    led_rgb_t color; // Used by the breathe, solid and blink effects
    uint8_t brightness;
} led_settings_t;

#define LED_DEFAULT_BRIGHTNESS 30
#define LED_SETTINGS_DEFAULT() \
    ((led_settings_t){.effect = LED_EFFECT_RAINBOW, .color = {0xff, 0x40, 0x00}, .brightness = LED_DEFAULT_BRIGHTNESS})

// "rainbow", "breathe", ...: the names used by the web API and the led command.
const char *led_effect_id(led_effect_t effect);
// "Rainbow", "Breathe", ...: the names shown on the screen and in the web page.
const char *led_effect_label(led_effect_t effect);
bool led_effect_parse(const char *id, led_effect_t *out);
bool led_effect_uses_color(led_effect_t effect);

// Holding button A steps through these colors.
#define LED_PALETTE_SIZE 8
#define LED_STATUS_JSON_MAX 768
extern const led_rgb_t led_palette[LED_PALETTE_SIZE];
// The palette color after the first palette entry equal to current, or the first entry.
led_rgb_t led_palette_next(led_rgb_t current);
// "Orange", "Red", ... for a palette color, NULL for any other color.
const char *led_palette_name(led_rgb_t color);

// Button B steps through these brightness levels.
#define LED_BRIGHTNESS_STEPS 4
extern const uint8_t led_brightness_steps[LED_BRIGHTNESS_STEPS];
// The first step above current, or the lowest step.
uint8_t led_brightness_next(uint8_t current);

void led_color_to_hex(led_rgb_t color, char out[8]);
// Accepts "#rrggbb" or "rrggbb".
bool led_color_parse(const char *text, led_rgb_t *out);

// The 8-bit color the effect shows at now_ms, before the brightness is applied.
led_rgb_t led_effect_color(const led_settings_t *settings, uint64_t now_ms);

// The value sent to the WS2812: the color scaled by brightness squared, so the
// percentage looks even to the eye. A lit channel stays at least 1 while brightness > 0.
led_rgb_t led_ws2812_scale(led_rgb_t color, uint8_t brightness);

// Buttons A and B: debounced, a short press is a click, holding one is a long press.
typedef enum {
    LED_BTN_NONE,
    LED_BTN_CLICK,
    LED_BTN_LONG_PRESS,
} led_btn_event_t;

#define LED_BTN_DEBOUNCE_MS 30
#define LED_BTN_LONG_PRESS_MS 700

typedef struct {
    bool raw;            // Last sampled level, true while pressed
    bool pressed;        // Debounced level
    bool long_reported;  // The current press already fired LED_BTN_LONG_PRESS
    uint64_t raw_since;  // When raw last changed
    uint64_t press_at;   // When the debounced press started
} led_button_t;

void led_button_init(led_button_t *button, bool pressed, uint64_t now_ms);
led_btn_event_t led_button_update(led_button_t *button, bool pressed, uint64_t now_ms);

// What the buttons do: A click, A long press and B click.
void led_settings_next_effect(led_settings_t *settings);
void led_settings_next_color(led_settings_t *settings);
void led_settings_next_brightness(led_settings_t *settings);

// Applies a JSON object such as {"effect":"solid","color":"#00ff88","brightness":50}
// or {"next":"effect"} ("effect", "color" or "brightness"). Fields that are absent keep
// their value. On error the settings are unchanged and err holds a message.
bool led_settings_apply_json(led_settings_t *settings, const char *json, char *err, size_t err_len);

typedef struct {
    const char *board;   // "AirQ"
    const char *ip;      // "" while offline
    bool hub_connected;
} led_status_info_t;

// {"board":...,"effect":...,"effects":[...],"palette":[...],"color":"#rrggbb","brightness":30,"ip":...,"hub":true}
// Returns the length like snprintf.
int led_status_json(const led_settings_t *settings, const led_status_info_t *info, char *buf, size_t len);

// --------------------------------------------------------------- e-ink screen ---

// What the 1.54" e-ink screen shows.
typedef struct {
    led_settings_t settings;
    char ip[16]; // Empty while Wi-Fi is not connected
    bool hub;    // EspHub connected
} led_screen_status_t;

bool led_screen_status_equal(const led_screen_status_t *a, const led_screen_status_t *b);

// The e-ink refresh policy. The screen follows the settings at a low rate: it waits until
// nothing has changed for LED_SCREEN_QUIET_MS and refreshes at most every
// LED_SCREEN_MIN_INTERVAL_MS. Refreshes are partial, except the first one, every
// LED_SCREEN_FULL_EVERY-th one, and one cleanup refresh LED_SCREEN_CLEANUP_MS after the
// last partial refresh.
#define LED_SCREEN_QUIET_MS 1500
#define LED_SCREEN_MIN_INTERVAL_MS 3000
#define LED_SCREEN_FULL_EVERY 30
#define LED_SCREEN_CLEANUP_MS (10 * 60 * 1000)

typedef enum {
    LED_SCREEN_WAIT,
    LED_SCREEN_PARTIAL,
    LED_SCREEN_FULL,
} led_screen_action_t;

typedef struct {
    bool started;              // The first refresh happened
    bool dirty;                // pending differs from what the panel shows
    led_screen_status_t shown;   // On the panel
    led_screen_status_t pending; // Latest status
    uint64_t changed_ms;       // When pending last changed
    uint64_t refreshed_ms;     // When the panel was last refreshed
    unsigned partials;         // Partial refreshes since the last full one
} led_screen_policy_t;

void led_screen_policy_init(led_screen_policy_t *policy);
// Feed the current status. When the result is not LED_SCREEN_WAIT, draw policy->shown
// with that kind of refresh.
led_screen_action_t led_screen_policy_update(led_screen_policy_t *policy, const led_screen_status_t *status,
                                             uint64_t now_ms);

#ifdef __cplusplus
}
#endif
