// SPDX-License-Identifier: MIT
#include "led_board.h"

#include <M5Unified.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_screen.h"

static const char *TAG = "board";

#define SCREEN_TASK_PERIOD_MS 100

static led_screen_reader_t s_read;
static M5Canvas *s_canvas;

void led_board_init(void)
{
    // M5Unified knows the AirQ (BOARD_ID): it holds battery power on GPIO46, finds the
    // e-ink panel and sets up the RGB LED on GPIO21. The first refresh clears the panel.
    auto cfg = M5.config();
    cfg.clear_display = true;
    cfg.internal_imu = false;
    cfg.internal_rtc = false;
    cfg.internal_spk = false;
    cfg.internal_mic = false;
    M5.begin(cfg);

    // The Stamp-S3A switches the RGB LED's power with GPIO38. The Stamp-S3 of the first
    // Air Quality powers the LED directly and leaves GPIO38 unconnected.
    const gpio_config_t power = {
        .pin_bit_mask = 1ULL << PIN_LED_POWER,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&power);
    gpio_set_level((gpio_num_t)PIN_LED_POWER, 1);

    // Buttons A and B pull their pins low while pressed.
    const gpio_config_t buttons = {
        .pin_bit_mask = (1ULL << PIN_BTN_A) | (1ULL << PIN_BTN_B),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&buttons);

    // Colors arrive already scaled (led_ws2812_scale()), so M5Unified passes them through.
    M5.Led.setAutoDisplay(false);
    M5.Led.setBrightness(255);
    if (!M5.Led.isEnabled()) ESP_LOGE(TAG, "RGB LED not found");
    led_board_led_write((led_rgb_t){0, 0, 0});

    M5.Display.setAutoDisplay(false);
    ESP_LOGI(TAG, "Board %d, e-ink %dx%d", (int)M5.getBoard(), (int)M5.Display.width(), (int)M5.Display.height());
}

void led_board_led_write(led_rgb_t color)
{
    M5.Led.setColor(0, color.r, color.g, color.b);
    M5.Led.display();
}

bool led_board_button_a(void)
{
    return gpio_get_level((gpio_num_t)PIN_BTN_A) == 0;
}

bool led_board_button_b(void)
{
    return gpio_get_level((gpio_num_t)PIN_BTN_B) == 0;
}

static void screen_task(void *arg)
{
    (void)arg;
    led_screen_policy_t policy;
    led_screen_policy_init(&policy);
    while (true) {
        led_screen_status_t status;
        s_read(&status);
        led_screen_action_t action = led_screen_policy_update(&policy, &status, esp_timer_get_time() / 1000);
        if (action != LED_SCREEN_WAIT) {
            int64_t start = esp_timer_get_time();
            led_screen_draw(s_canvas, &policy.shown);
            // Partial refreshes do not flash; a full one clears their ghosting.
            M5.Display.setEpdMode(action == LED_SCREEN_FULL ? epd_mode_t::epd_quality : epd_mode_t::epd_fastest);
            M5.Display.startWrite();
            s_canvas->pushSprite(&M5.Display, 0, 0);
            M5.Display.endWrite();
            M5.Display.display();
            M5.Display.waitDisplay();
            ESP_LOGD(TAG, "%s refresh in %d ms", action == LED_SCREEN_FULL ? "Full" : "Partial",
                     (int)((esp_timer_get_time() - start) / 1000));
        }
        vTaskDelay(pdMS_TO_TICKS(SCREEN_TASK_PERIOD_MS));
    }
}

bool led_board_start_screen(led_screen_reader_t read)
{
    s_read = read;
    s_canvas = new M5Canvas(&M5.Display);
    s_canvas->setColorDepth(1);
    if (!s_canvas->createSprite(LED_SCREEN_WIDTH, LED_SCREEN_HEIGHT)) {
        ESP_LOGE(TAG, "No memory for the screen buffer");
        return false;
    }
    return xTaskCreate(screen_task, "screen", 6144, NULL, 3, NULL) == pdPASS;
}
