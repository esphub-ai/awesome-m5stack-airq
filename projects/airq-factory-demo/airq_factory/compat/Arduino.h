// SPDX-License-Identifier: MIT
// The Arduino-ESP32 2.0.14 core calls made by M5Stack's AirQUserDemo and the Sensirion, BM8563 and
// OneButton libraries it uses, implemented on ESP-IDF. Only what that code calls is provided.
#pragma once

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <algorithm>
#include <cstdlib>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "WString.h"
#include "IPAddress.h"

using std::abs;
using std::max;
using std::min;

#ifndef APP_CPU_NUM
#define APP_CPU_NUM 1
#endif

#define LOW 0x0
#define HIGH 0x1
#define INPUT 0x01
#define OUTPUT 0x03
#define PULLUP 0x04
#define INPUT_PULLUP 0x05

typedef uint8_t byte;
class Stream;  // declared by Sensirion Core's SHDLC (UART) header, which is not used
typedef bool boolean;

// Arduino log_x() goes through ESP-IDF logging, so EspHub remote logs receive it.
#define ARDUINO_LOG_TAG "airq"
#define log_e(format, ...) ESP_LOGE(ARDUINO_LOG_TAG, format, ##__VA_ARGS__)
#define log_w(format, ...) ESP_LOGW(ARDUINO_LOG_TAG, format, ##__VA_ARGS__)
#define log_i(format, ...) ESP_LOGI(ARDUINO_LOG_TAG, format, ##__VA_ARGS__)
#define log_d(format, ...) ESP_LOGD(ARDUINO_LOG_TAG, format, ##__VA_ARGS__)
#define log_v(format, ...) ESP_LOGV(ARDUINO_LOG_TAG, format, ##__VA_ARGS__)

void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
int digitalRead(uint8_t pin);
uint16_t analogRead(uint8_t pin);
unsigned long millis(void);
unsigned long micros(void);
void delay(uint32_t ms);
void yield(void);

// Arduino-ESP32 2.x LEDC API: one channel drives the buzzer.
void ledcAttachPin(uint8_t pin, uint8_t channel);
void ledcDetachPin(uint8_t pin);
uint32_t ledcWriteTone(uint8_t channel, uint32_t freq);

// esp32-hal-time.c
void configTzTime(const char *tz, const char *server1, const char *server2 = nullptr,
                  const char *server3 = nullptr);
bool getLocalTime(struct tm *info, uint32_t ms = 5000);

// Serial is the ESP-IDF console; its output goes through ESP_LOGI.
class HardwareSerial {
public:
    void begin(unsigned long) {}
    size_t println(const struct tm *timeinfo, const char *format = nullptr);
    size_t println(const char *text = "");
    size_t println(const String &text) { return println(text.c_str()); }
};
extern HardwareSerial Serial;

class EspClass {
public:
    const char *getSdkVersion(void);
    const char *getChipModel(void);
    uint8_t getChipRevision(void);
    uint32_t getCpuFreqMHz(void);
    uint32_t getHeapSize(void);
    uint32_t getFreeHeap(void);
    [[noreturn]] void restart(void);
};
extern EspClass ESP;
