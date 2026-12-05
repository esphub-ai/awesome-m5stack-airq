// SPDX-License-Identifier: MIT
// Arduino WiFi on top of the station EspHub manages (eh_manage_wifi() runs before setup()).
// The sketch's SoftAP setup is not available: softAP() fails and reports no stations, and
// begin(ssid, password) saves the network in EspHub, which joins it on its next connection cycle.
#pragma once

#include <stdint.h>

#include "esp_event.h"
#include "esp_netif_types.h"
#include "esp_wifi_types.h"
#include "IPAddress.h"
#include "WString.h"

typedef enum {
    ARDUINO_EVENT_WIFI_STA_GOT_IP,
    ARDUINO_EVENT_WIFI_STA_DISCONNECTED,
    ARDUINO_EVENT_MAX,
} WiFiEvent_t;

typedef union {
    wifi_event_sta_disconnected_t wifi_sta_disconnected;
    ip_event_got_ip_t got_ip;
} WiFiEventInfo_t;

typedef void (*WiFiEventFuncCb)(WiFiEvent_t event, WiFiEventInfo_t info);

typedef enum {
    WL_IDLE_STATUS = 0,
    WL_CONNECTED = 3,
    WL_DISCONNECTED = 6,
} wl_status_t;

#define WIFI_AP_STA WIFI_MODE_APSTA
#define WIFI_SCAN_FAILED (-2)

class WiFiClass {
public:
    bool mode(wifi_mode_t mode);
    bool begin(const char *ssid, const char *password = nullptr);
    bool disconnect(bool wifioff = false);
    bool isConnected(void);
    wl_status_t status(void) { return isConnected() ? WL_CONNECTED : WL_DISCONNECTED; }
    IPAddress localIP(void);
    String macAddress(void);
    String SSID(void);
    String SSID(uint8_t index);
    int16_t scanNetworks(void);
    void scanDelete(void);
    // Replays the current connection to a GOT_IP callback registered after EspHub connected.
    void onEvent(WiFiEventFuncCb callback, WiFiEvent_t event);

    bool softAP(const char *ssid, const char *password = nullptr);
    bool softAPdisconnect(bool wifioff = false);
    uint8_t softAPgetStationNum(void) { return 0; }
    String softAPSSID(void) { return String(); }
};

extern WiFiClass WiFi;
