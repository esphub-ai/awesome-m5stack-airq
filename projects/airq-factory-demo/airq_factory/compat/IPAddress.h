// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

#include "WString.h"

// An IPv4 address in lwIP byte order (the first octet in the lowest byte), as in Arduino-ESP32.
class IPAddress {
public:
    IPAddress() = default;
    IPAddress(uint32_t address) : _address(address) {}
    String toString() const;
    operator uint32_t() const { return _address; }

private:
    uint32_t _address = 0;
};
