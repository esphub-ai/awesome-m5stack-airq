// SPDX-License-Identifier: MIT
// Arduino HTTPClient on esp_http_client: the plain HTTP requests EzData makes.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "WString.h"

#define HTTP_CODE_OK 200

class HTTPClient {
public:
    ~HTTPClient() { end(); }
    bool begin(const String &url);
    void addHeader(const String &name, const String &value);
    int GET(void) { return sendRequest("GET", nullptr, 0); }
    int POST(uint8_t *payload, size_t size) { return sendRequest("POST", payload, size); }
    int POST(const String &payload) { return sendRequest("POST", (const uint8_t *)payload.c_str(), payload.length()); }
    int sendRequest(const char *method, const uint8_t *payload = nullptr, size_t size = 0);
    String getString(void) { return _response; }
    void end(void);

private:
    void *_client = nullptr;
    String _response;
};
