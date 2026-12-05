// SPDX-License-Identifier: MIT
// Arduino Preferences on NVS (the same namespace and key names as Arduino-ESP32).
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "nvs.h"

class Preferences {
public:
    bool begin(const char *name, bool readOnly = false);
    void end(void);
    uint32_t getUInt(const char *key, uint32_t defaultValue = 0);
    size_t putUInt(const char *key, uint32_t value);
    long getLong(const char *key, long defaultValue = 0);
    size_t putLong(const char *key, long value);

private:
    nvs_handle_t _handle = 0;
    bool _started = false;
};
