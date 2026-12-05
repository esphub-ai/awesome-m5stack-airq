// SPDX-License-Identifier: MIT
// Arduino TwoWire on the ESP-IDF I2C master driver. Each call is one bus transaction under a lock;
// endTransmission(false) keeps the register address for the repeated-start read that follows.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define I2C_BUFFER_LENGTH 128

class TwoWire {
public:
    explicit TwoWire(int port) : _port(port) {}
    bool begin(int sda, int scl, uint32_t frequency = 100000);
    // Arduino-ESP32 overloads these for every integer type; templates accept them all.
    template <typename A>
    void beginTransmission(A address) { begin_transmission((uint16_t)address); }
    uint8_t endTransmission(bool sendStop = true);
    template <typename A, typename S>
    uint8_t requestFrom(A address, S size, int sendStop = 1) { return (uint8_t)request_from((uint16_t)address, (size_t)size, sendStop != 0); }
    size_t write(uint8_t data);
    size_t write(const uint8_t *data, size_t size);
    int available(void) { return (int)(_rx_len - _rx_pos); }
    int read(void) { return _rx_pos < _rx_len ? _rx[_rx_pos++] : -1; }
    int peek(void) { return _rx_pos < _rx_len ? _rx[_rx_pos] : -1; }

private:
    void begin_transmission(uint16_t address);
    size_t request_from(uint16_t address, size_t size, bool sendStop);
    void *device(uint16_t address);

    int _port;
    void *_bus = nullptr;
    SemaphoreHandle_t _lock = nullptr;
    struct Device {
        uint16_t address;
        void *handle;
    } _devices[8] = {};
    uint16_t _tx_address = 0;
    uint8_t _tx[I2C_BUFFER_LENGTH] = {};
    size_t _tx_len = 0;
    bool _tx_pending = false;  // endTransmission(false): written by the next requestFrom()
    uint8_t _rx[I2C_BUFFER_LENGTH] = {};
    size_t _rx_len = 0;
    size_t _rx_pos = 0;
};

extern TwoWire Wire;
