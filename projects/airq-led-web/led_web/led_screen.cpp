// SPDX-License-Identifier: MIT
#include "led_screen.h"

#include <stdio.h>

namespace {

constexpr int W = LED_SCREEN_WIDTH;
constexpr int H = LED_SCREEN_HEIGHT;
constexpr int MARGIN = 8;
constexpr int HEADER_H = 22;
constexpr int DIVIDER_Y = 99;    // Between the LED settings and the web address
constexpr int QR_X = -3;         // The panel's white border adds to the quiet zone on the left
constexpr int QR_W = 93;         // 3 px modules for a version 2 code: 75 px plus a 9 px border
constexpr int COL_X = 88;        // Right-hand column next to the QR code

const lgfx::IFont *const kLabel = &fonts::Font0; // 6x8, upper-case captions
const lgfx::IFont *const kSmall = &fonts::FreeSans9pt7b;
const lgfx::IFont *const kBold = &fonts::FreeSansBold9pt7b;
const lgfx::IFont *const kEffect = &fonts::FreeSansBold18pt7b;

void text(lgfx::LovyanGFX *gfx, const char *s, int x, int y, const lgfx::IFont *font, textdatum_t datum,
          uint32_t color = TFT_BLACK)
{
    gfx->setFont(font);
    gfx->setTextDatum(datum);
    gfx->setTextColor(color);
    gfx->drawString(s, x, y);
}

// Draws s in the first font that fits in width.
void fit_text(lgfx::LovyanGFX *gfx, const char *s, int x, int y, int width)
{
    static const lgfx::IFont *const fonts_by_size[] = {kBold, &fonts::DejaVu12, kLabel};
    for (const lgfx::IFont *font : fonts_by_size) {
        gfx->setFont(font);
        if (gfx->textWidth(s) <= width || font == kLabel) {
            text(gfx, s, x, y, font, textdatum_t::middle_left);
            return;
        }
    }
}

void header(lgfx::LovyanGFX *gfx, bool hub)
{
    gfx->fillRect(0, 0, W, HEADER_H, TFT_BLACK);
    text(gfx, "AirQ LED", MARGIN, HEADER_H / 2 + 1, kBold, textdatum_t::middle_left, TFT_WHITE);
    // EspHub connection: a filled dot while connected, a ring while offline.
    const int dot_x = W - MARGIN - 4;
    if (hub) {
        gfx->fillCircle(dot_x, HEADER_H / 2, 4, TFT_WHITE);
    } else {
        gfx->drawCircle(dot_x, HEADER_H / 2, 4, TFT_WHITE);
    }
    text(gfx, "EspHub", dot_x - 9, HEADER_H / 2 + 1, kSmall, textdatum_t::middle_right, TFT_WHITE);
}

void effect_row(lgfx::LovyanGFX *gfx, const led_settings_t *s)
{
    char pos[12];
    snprintf(pos, sizeof(pos), "%u/%u", (unsigned)s->effect + 1, (unsigned)LED_EFFECT_COUNT);
    text(gfx, "EFFECT", MARGIN, 27, kLabel, textdatum_t::top_left);
    text(gfx, pos, W - MARGIN, 27, kLabel, textdatum_t::top_right);
    // No effect name has a descender.
    text(gfx, led_effect_label(s->effect), MARGIN - 1, 61, kEffect, textdatum_t::baseline_left);
}

void color_row(lgfx::LovyanGFX *gfx, const led_settings_t *s)
{
    const int y = 68;
    text(gfx, "COLOR", MARGIN, y, kLabel, textdatum_t::top_left);
    char value[32];
    if (s->effect == LED_EFFECT_RAINBOW) {
        snprintf(value, sizeof(value), "All hues");
    } else if (s->effect == LED_EFFECT_CANDLE) {
        snprintf(value, sizeof(value), "Warm flame");
    } else if (s->effect == LED_EFFECT_OFF) {
        snprintf(value, sizeof(value), "-");
    } else {
        char hex[8];
        led_color_to_hex(s->color, hex);
        const char *name = led_palette_name(s->color);
        snprintf(value, sizeof(value), "%s %s", name ? name : "Custom", hex);
    }
    text(gfx, value, W - MARGIN, y + 8, kBold, textdatum_t::baseline_right);
}

void brightness_row(lgfx::LovyanGFX *gfx, const led_settings_t *s)
{
    const int y = 85;
    char pct[8];
    snprintf(pct, sizeof(pct), "%u%%", (unsigned)s->brightness);
    text(gfx, "LEVEL", MARGIN, y, kLabel, textdatum_t::top_left);
    text(gfx, pct, W - MARGIN, y + 8, kBold, textdatum_t::baseline_right);
    // Bar between the caption and the percentage.
    const int bx = MARGIN + 36, bw = W - MARGIN - 48 - bx, bh = 10, by = y - 1;
    gfx->drawRect(bx, by, bw, bh, TFT_BLACK);
    const int fill = (bw - 4) * s->brightness / 100;
    if (fill > 0) gfx->fillRect(bx + 2, by + 2, fill, bh - 4, TFT_BLACK);
}

void web_block(lgfx::LovyanGFX *gfx, const led_screen_status_t *status)
{
    gfx->drawFastHLine(0, DIVIDER_Y, W, TFT_BLACK);
    const int qy = DIVIDER_Y + 1;
    const int col_w = W - 4 - COL_X;
    if (status->ip[0]) {
        char url[32];
        snprintf(url, sizeof(url), "http://%s/", status->ip);
        // First: the code clears its whole square, including part of the right-hand column.
        gfx->qrcode(url, QR_X, qy, QR_W, 2);
        text(gfx, "http://", COL_X, DIVIDER_Y + 27, kSmall, textdatum_t::middle_left);
        fit_text(gfx, status->ip, COL_X, DIVIDER_Y + 44, col_w);
    } else {
        // No QR code until there is an address: an empty frame keeps the layout.
        const int inset = 18;
        gfx->drawRect(QR_X + inset, qy + inset, QR_W - 2 * inset, QR_W - 2 * inset, TFT_BLACK);
        text(gfx, "Wi-Fi", QR_X + QR_W / 2, qy + QR_W / 2 - 7, kSmall, textdatum_t::middle_center);
        text(gfx, "...", QR_X + QR_W / 2, qy + QR_W / 2 + 7, kSmall, textdatum_t::middle_center);
        text(gfx, "Connecting", COL_X, DIVIDER_Y + 27, kSmall, textdatum_t::middle_left);
        text(gfx, "to Wi-Fi", COL_X, DIVIDER_Y + 44, kSmall, textdatum_t::middle_left);
    }
    text(gfx, "WEB PAGE", COL_X, DIVIDER_Y + 9, kLabel, textdatum_t::top_left);
    text(gfx, "A: effect", COL_X, H - 37, kLabel, textdatum_t::top_left);
    text(gfx, "hold A: color", COL_X, H - 26, kLabel, textdatum_t::top_left);
    text(gfx, "B: brightness", COL_X, H - 15, kLabel, textdatum_t::top_left);
}

} // namespace

void led_screen_draw(lgfx::LovyanGFX *gfx, const led_screen_status_t *status)
{
    gfx->startWrite();
    gfx->fillScreen(TFT_WHITE);
    header(gfx, status->hub);
    effect_row(gfx, &status->settings);
    color_row(gfx, &status->settings);
    brightness_row(gfx, &status->settings);
    web_block(gfx, status);
    gfx->endWrite();
}
