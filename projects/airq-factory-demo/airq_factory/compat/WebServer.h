// SPDX-License-Identifier: MIT
// Arduino WebServer on esp_http_server. Handlers run in the httpd task, one request at a time,
// so arg("plain"), send() and streamFile() act on the request being handled.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "Arduino.h"
#include "esp_http_server.h"
#include "FS.h"
#include "WiFi.h"
#include "WString.h"

typedef enum http_method HTTPMethod;
typedef void (*THandlerFunction)(void);

class WebServer {
public:
    explicit WebServer(int port = 80) : _port(port) {}
    void begin(void);
    void close(void);
    void handleClient(void) {}
    void on(const char *uri, HTTPMethod method, THandlerFunction handler);
    void onNotFound(THandlerFunction handler) { _not_found = handler; }
    void serveStatic(const char *uri, fs::FS &fs, const char *path);
    String arg(const char *name);
    void send(int code, const char *content_type, const String &content);
    void send(int code, const char *content_type, const char *content) { send(code, content_type, String(content)); }
    size_t streamFile(fs::File &file, const char *content_type);

private:
    static esp_err_t dispatch(httpd_req_t *req);
    static esp_err_t not_found(httpd_req_t *req, httpd_err_code_t error);

    struct Route {
        const char *uri;
        HTTPMethod method;
        THandlerFunction handler;
        fs::FS *fs;
        const char *path;
    };
    static constexpr size_t kMaxRoutes = 16;
    int _port;
    httpd_handle_t _server = nullptr;
    Route _routes[kMaxRoutes] = {};
    size_t _route_count = 0;
    THandlerFunction _not_found = nullptr;
    httpd_req_t *_req = nullptr;
    String _body;
    bool _body_read = false;
    bool _sent = false;
    static WebServer *s_active_server;  // for the 404 handler, which has no user context
};
