// SPDX-License-Identifier: MIT
// ESP-IDF implementation of the Arduino-ESP32 2.0.14 APIs declared in this directory.
#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
#include <sys/stat.h>

#include <string>

#include "Arduino.h"
#include "FS.h"
#include "HTTPClient.h"
#include "IPAddress.h"
#include "LittleFS.h"
#include "Preferences.h"
#include "WString.h"
#include "WebServer.h"
#include "WiFi.h"
#include "Wire.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "eh_agent.h"
#include "eh_agent_ext.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_chip_info.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_idf_version.h"
#include "esp_littlefs.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "nvs.h"
#include "sdkconfig.h"

static const char *TAG = "arduino";

// ------------------------------------------------------------------------------------ core ---

HardwareSerial Serial;
EspClass ESP;

void pinMode(uint8_t pin, uint8_t mode)
{
    gpio_config_t config = {};
    config.pin_bit_mask = 1ULL << pin;
    config.mode = (mode & OUTPUT) == OUTPUT ? GPIO_MODE_INPUT_OUTPUT : GPIO_MODE_INPUT;
    config.pull_up_en = (mode & PULLUP) ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
    config.pull_down_en = GPIO_PULLDOWN_DISABLE;
    config.intr_type = GPIO_INTR_DISABLE;
    if (mode == OUTPUT) config.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_config(&config);
}

void digitalWrite(uint8_t pin, uint8_t value)
{
    gpio_set_level((gpio_num_t)pin, value ? 1 : 0);
}

int digitalRead(uint8_t pin)
{
    return gpio_get_level((gpio_num_t)pin);
}

uint16_t analogRead(uint8_t pin)
{
    // Arduino-ESP32 defaults: 12 bits, 11 dB (ADC_ATTEN_DB_12 in ESP-IDF 5).
    static adc_oneshot_unit_handle_t units[2];
    adc_unit_t unit;
    adc_channel_t channel;
    if (adc_oneshot_io_to_channel(pin, &unit, &channel) != ESP_OK) return 0;
    if (!units[unit]) {
        adc_oneshot_unit_init_cfg_t init = {};
        init.unit_id = unit;
        if (adc_oneshot_new_unit(&init, &units[unit]) != ESP_OK) return 0;
    }
    adc_oneshot_chan_cfg_t config = {};
    config.atten = ADC_ATTEN_DB_12;
    config.bitwidth = ADC_BITWIDTH_12;
    adc_oneshot_config_channel(units[unit], channel, &config);
    int raw = 0;
    esp_err_t err = adc_oneshot_read(units[unit], channel, &raw);
    if (err != ESP_OK) {
        // ADC2 is shared with Wi-Fi on the ESP32-S3, as with analogRead() on Arduino-ESP32.
        ESP_LOGW(TAG, "analogRead(%u): %s", pin, esp_err_to_name(err));
        return 0;
    }
    return (uint16_t)raw;
}

unsigned long millis(void)
{
    return (unsigned long)(esp_timer_get_time() / 1000);
}

unsigned long micros(void)
{
    return (unsigned long)esp_timer_get_time();
}

void delay(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

void yield(void)
{
    vTaskDelay(0);
}

// Arduino-ESP32 2.x LEDC: ledcWriteTone() sets up a 10-bit channel at the frequency and drives
// it at 50 %; ledcDetachPin() disconnects the pin, so tones on that channel are silent.
static int s_ledc_pin = -1;
static bool s_ledc_ready;

void ledcAttachPin(uint8_t pin, uint8_t channel)
{
    if (!s_ledc_ready) {
        ledc_timer_config_t timer = {};
        timer.speed_mode = LEDC_LOW_SPEED_MODE;
        timer.duty_resolution = LEDC_TIMER_10_BIT;
        timer.timer_num = LEDC_TIMER_0;
        timer.freq_hz = 1000;
        timer.clk_cfg = LEDC_AUTO_CLK;
        if (ledc_timer_config(&timer) != ESP_OK) return;
        s_ledc_ready = true;
    }
    ledc_channel_config_t config = {};
    config.gpio_num = pin;
    config.speed_mode = LEDC_LOW_SPEED_MODE;
    config.channel = (ledc_channel_t)(channel % LEDC_CHANNEL_MAX);
    config.timer_sel = LEDC_TIMER_0;
    config.duty = 0;
    if (ledc_channel_config(&config) == ESP_OK) s_ledc_pin = pin;
}

void ledcDetachPin(uint8_t pin)
{
    if (s_ledc_pin == pin) {
        ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
        s_ledc_pin = -1;
    }
    gpio_reset_pin((gpio_num_t)pin);
}

uint32_t ledcWriteTone(uint8_t channel, uint32_t freq)
{
    ledc_channel_t ch = (ledc_channel_t)(channel % LEDC_CHANNEL_MAX);
    if (s_ledc_pin < 0) return 0;  // Detached: the buzzer stays silent.
    if (freq == 0) {
        ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, 0);
        ledc_update_duty(LEDC_LOW_SPEED_MODE, ch);
        return 0;
    }
    if (ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, freq) != ESP_OK) return 0;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, 0x1FF);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, ch);
    return freq;
}

// lwIP keeps the server name pointers, so they are copied.
static char s_ntp_servers[3][64];

void configTzTime(const char *tz, const char *server1, const char *server2, const char *server3)
{
    if (esp_sntp_enabled()) esp_sntp_stop();
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    const char *servers[3] = {server1, server2, server3};
    for (int i = 0; i < 3; ++i) {
        strlcpy(s_ntp_servers[i], servers[i] ? servers[i] : "", sizeof(s_ntp_servers[i]));
        esp_sntp_setservername(i, servers[i] ? s_ntp_servers[i] : nullptr);
    }
    esp_sntp_init();
    setenv("TZ", tz, 1);
    tzset();
}

bool getLocalTime(struct tm *info, uint32_t ms)
{
    uint32_t start = millis();
    time_t now;
    while ((millis() - start) <= ms) {
        time(&now);
        localtime_r(&now, info);
        if (info->tm_year > (2016 - 1900)) return true;
        delay(10);
    }
    return false;
}

size_t HardwareSerial::println(const struct tm *timeinfo, const char *format)
{
    char text[64];
    size_t n = strftime(text, sizeof(text), format ? format : "%c", timeinfo);
    ESP_LOGI(TAG, "%s", text);
    return n;
}

size_t HardwareSerial::println(const char *text)
{
    ESP_LOGI(TAG, "%s", text);
    return strlen(text);
}

const char *EspClass::getSdkVersion(void)
{
    return esp_get_idf_version();
}

const char *EspClass::getChipModel(void)
{
    esp_chip_info_t info;
    esp_chip_info(&info);
    switch (info.model) {
    case CHIP_ESP32S3: return "ESP32-S3";
    case CHIP_ESP32S2: return "ESP32-S2";
    case CHIP_ESP32C3: return "ESP32-C3";
    case CHIP_ESP32: return "ESP32-D0WD";
    default: return "UNKNOWN";
    }
}

uint8_t EspClass::getChipRevision(void)
{
    esp_chip_info_t info;
    esp_chip_info(&info);
    return (uint8_t)info.revision;
}

uint32_t EspClass::getCpuFreqMHz(void)
{
    return CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
}

uint32_t EspClass::getHeapSize(void)
{
    return heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
}

uint32_t EspClass::getFreeHeap(void)
{
    return heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
}

void EspClass::restart(void)
{
    esp_restart();
}

// ---------------------------------------------------------------------------------- String ---

String::String(long long value, unsigned char base)
{
    if (base == 10) {
        _s = std::to_string(value);
    } else {
        *this = String((unsigned long long)value, base);
    }
}

String::String(unsigned long long value, unsigned char base)
{
    if (base < 2 || base > 36) base = 10;
    char text[66];
    char *p = text + sizeof(text) - 1;
    *p = '\0';
    do {
        unsigned digit = (unsigned)(value % base);
        *--p = (char)(digit < 10 ? '0' + digit : 'a' + digit - 10);
        value /= base;
    } while (value);
    _s = p;
}

String::String(double value, unsigned int decimals)
{
    char text[64];
    snprintf(text, sizeof(text), "%.*f", (int)decimals, value);
    _s = text;
}

int String::indexOf(char c, unsigned int from) const
{
    size_t at = _s.find(c, from);
    return at == std::string::npos ? -1 : (int)at;
}

int String::indexOf(const String &text, unsigned int from) const
{
    size_t at = _s.find(text._s, from);
    return at == std::string::npos ? -1 : (int)at;
}

String String::substring(unsigned int left, unsigned int right) const
{
    if (left > right) std::swap(left, right);
    if (left >= _s.size()) return String();
    if (right > _s.size()) right = (unsigned int)_s.size();
    String out;
    out._s = _s.substr(left, right - left);
    return out;
}

void String::replace(char find, char with)
{
    for (char &c : _s) {
        if (c == find) c = with;
    }
}

void String::replace(const String &find, const String &with)
{
    if (find._s.empty()) return;
    size_t at = 0;
    while ((at = _s.find(find._s, at)) != std::string::npos) {
        _s.replace(at, find._s.size(), with._s);
        at += with._s.size();
    }
}

void String::toUpperCase()
{
    for (char &c : _s) c = (char)toupper((unsigned char)c);
}

void String::toLowerCase()
{
    for (char &c : _s) c = (char)tolower((unsigned char)c);
}

void String::trim()
{
    size_t begin = _s.find_first_not_of(" \t\r\n");
    size_t end = _s.find_last_not_of(" \t\r\n");
    _s = begin == std::string::npos ? std::string() : _s.substr(begin, end - begin + 1);
}

String operator+(const String &lhs, const String &rhs)
{
    String out(lhs);
    out += rhs;
    return out;
}

String operator+(const String &lhs, const char *rhs)
{
    String out(lhs);
    out += rhs;
    return out;
}

String operator+(const char *lhs, const String &rhs)
{
    String out(lhs);
    out += rhs;
    return out;
}

String operator+(const String &lhs, char rhs)
{
    String out(lhs);
    out += rhs;
    return out;
}

String IPAddress::toString() const
{
    char text[16];
    snprintf(text, sizeof(text), "%u.%u.%u.%u", (unsigned)(_address & 0xff), (unsigned)((_address >> 8) & 0xff),
             (unsigned)((_address >> 16) & 0xff), (unsigned)(_address >> 24));
    return String(text);
}

// --------------------------------------------------------------------------------- TwoWire ---

TwoWire Wire(0);

#define WIRE_TIMEOUT_MS 50  // Arduino-ESP32 default

bool TwoWire::begin(int sda, int scl, uint32_t frequency)
{
    if (!_lock) _lock = xSemaphoreCreateRecursiveMutex();
    if (_bus) return true;
    i2c_master_bus_config_t config = {};
    config.i2c_port = (i2c_port_num_t)_port;
    config.sda_io_num = (gpio_num_t)sda;
    config.scl_io_num = (gpio_num_t)scl;
    config.clk_source = I2C_CLK_SRC_DEFAULT;
    config.glitch_ignore_cnt = 7;
    config.flags.enable_internal_pullup = true;
    i2c_master_bus_handle_t bus;
    esp_err_t err = i2c_new_master_bus(&config, &bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2C bus on SDA %d SCL %d: %s", sda, scl, esp_err_to_name(err));
        return false;
    }
    _bus = bus;
    _devices[0].address = 0xffff;
    for (auto &d : _devices) d = {0xffff, nullptr};
    (void)frequency;
    return true;
}

void *TwoWire::device(uint16_t address)
{
    for (auto &d : _devices) {
        if (d.handle && d.address == address) return d.handle;
    }
    for (auto &d : _devices) {
        if (!d.handle) {
            i2c_device_config_t config = {};
            config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
            config.device_address = address;
            config.scl_speed_hz = 100000;
            i2c_master_dev_handle_t handle;
            if (i2c_master_bus_add_device((i2c_master_bus_handle_t)_bus, &config, &handle) != ESP_OK) return nullptr;
            d = {address, handle};
            return handle;
        }
    }
    return nullptr;
}

void TwoWire::begin_transmission(uint16_t address)
{
    if (_lock) xSemaphoreTakeRecursive(_lock, portMAX_DELAY);
    _tx_address = address;
    _tx_len = 0;
    _tx_pending = false;
}

size_t TwoWire::write(uint8_t data)
{
    if (_tx_len >= sizeof(_tx)) return 0;
    _tx[_tx_len++] = data;
    return 1;
}

size_t TwoWire::write(const uint8_t *data, size_t size)
{
    size_t n = 0;
    while (n < size && write(data[n])) ++n;
    return n;
}

static uint8_t wire_error(esp_err_t err)
{
    // Arduino endTransmission(): 0 ok, 2 address NACK, 4 other, 5 timeout.
    switch (err) {
    case ESP_OK: return 0;
    case ESP_ERR_TIMEOUT: return 5;
    case ESP_ERR_NOT_FOUND:
    case ESP_ERR_INVALID_STATE:
    case ESP_ERR_INVALID_RESPONSE: return 2;
    default: return 4;
    }
}

uint8_t TwoWire::endTransmission(bool sendStop)
{
    if (!_bus) {
        if (_lock) xSemaphoreGiveRecursive(_lock);
        return 4;
    }
    if (!sendStop) {
        _tx_pending = true;  // The lock is held until requestFrom() completes the transfer.
        return 0;
    }
    void *dev = device(_tx_address);
    esp_err_t err;
    if (!dev) {
        err = ESP_FAIL;
    } else if (_tx_len == 0) {
        err = i2c_master_probe((i2c_master_bus_handle_t)_bus, _tx_address, WIRE_TIMEOUT_MS);
    } else {
        err = i2c_master_transmit((i2c_master_dev_handle_t)dev, _tx, _tx_len, WIRE_TIMEOUT_MS);
    }
    _tx_len = 0;
    if (_lock) xSemaphoreGiveRecursive(_lock);
    return wire_error(err);
}

size_t TwoWire::request_from(uint16_t address, size_t size, bool sendStop)
{
    (void)sendStop;
    if (_lock) xSemaphoreTakeRecursive(_lock, portMAX_DELAY);
    bool pending = _tx_pending;
    _rx_len = _rx_pos = 0;
    if (size > sizeof(_rx)) size = sizeof(_rx);
    void *dev = _bus ? device(address) : nullptr;
    esp_err_t err = ESP_FAIL;
    if (dev && size > 0) {
        if (pending && _tx_address == address && _tx_len > 0) {
            err = i2c_master_transmit_receive((i2c_master_dev_handle_t)dev, _tx, _tx_len, _rx, size, WIRE_TIMEOUT_MS);
        } else {
            err = i2c_master_receive((i2c_master_dev_handle_t)dev, _rx, size, WIRE_TIMEOUT_MS);
        }
    }
    if (err == ESP_OK) _rx_len = size;
    _tx_len = 0;
    _tx_pending = false;
    if (_lock) {
        xSemaphoreGiveRecursive(_lock);
        if (pending) xSemaphoreGiveRecursive(_lock);  // taken by beginTransmission()
    }
    return _rx_len;
}

// ------------------------------------------------------------------------------------ WiFi ---

WiFiClass WiFi;

struct WiFiHandler {
    WiFiEventFuncCb callback;
    WiFiEvent_t event;
};
struct WiFiQueued {
    WiFiEvent_t event;
    WiFiEventInfo_t info;
    WiFiEventFuncCb only;  // a replay for one late callback, or nullptr for all of them
};
static WiFiHandler s_handlers[8];
static size_t s_handler_count;
static QueueHandle_t s_wifi_events;
static eh_ap_t s_scan[20];
static int s_scan_count;

static void wifi_event_task(void *arg)
{
    (void)arg;
    WiFiQueued queued;
    for (;;) {
        if (xQueueReceive(s_wifi_events, &queued, portMAX_DELAY) != pdTRUE) continue;
        for (size_t i = 0; i < s_handler_count; ++i) {
            if (s_handlers[i].event != queued.event) continue;
            if (queued.only && queued.only != s_handlers[i].callback) continue;
            s_handlers[i].callback(queued.event, queued.info);
        }
    }
}

static void post_wifi_event(WiFiEvent_t event, const WiFiEventInfo_t &info, WiFiEventFuncCb only)
{
    WiFiQueued queued = {event, info, only};
    if (xQueueSend(s_wifi_events, &queued, pdMS_TO_TICKS(10)) != pdTRUE) ESP_LOGW(TAG, "WiFi event dropped");
}

static void on_wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    WiFiEventInfo_t info;
    memset(&info, 0, sizeof(info));
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        memcpy(&info.wifi_sta_disconnected, data, sizeof(info.wifi_sta_disconnected));
        post_wifi_event(ARDUINO_EVENT_WIFI_STA_DISCONNECTED, info, nullptr);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        memcpy(&info.got_ip, data, sizeof(info.got_ip));
        post_wifi_event(ARDUINO_EVENT_WIFI_STA_GOT_IP, info, nullptr);
    }
}

static void wifi_events_start(void)
{
    if (s_wifi_events) return;
    s_wifi_events = xQueueCreate(8, sizeof(WiFiQueued));
    // Arduino-ESP32 runs WiFi callbacks in its own "arduino_events" task.
    xTaskCreatePinnedToCore(wifi_event_task, "arduino_events", 6144, nullptr, 5, nullptr, APP_CPU_NUM);
    esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, on_wifi_event, nullptr);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi_event, nullptr);
}

static esp_netif_t *sta_netif(void)
{
    return esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
}

bool WiFiClass::mode(wifi_mode_t mode)
{
    (void)mode;
    wifi_events_start();  // EspHub already runs the station; there is no SoftAP.
    return true;
}

bool WiFiClass::begin(const char *ssid, const char *password)
{
    wifi_events_start();
    if (!ssid || !ssid[0]) return true;  // EspHub reconnects to its saved networks by itself.
    esp_err_t err = eh_wifi_add(ssid, password ? password : "", false);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Saving Wi-Fi \"%s\" in EspHub failed: %s", ssid, esp_err_to_name(err));
        return false;
    }
    ESP_LOGI(TAG, "Saved Wi-Fi \"%s\" in EspHub", ssid);
    return true;
}

bool WiFiClass::disconnect(bool wifioff)
{
    (void)wifioff;  // EspHub owns the station and its connection to the Hub.
    return true;
}

bool WiFiClass::isConnected(void)
{
    esp_netif_t *netif = sta_netif();
    esp_netif_ip_info_t ip = {};
    return netif && esp_netif_is_netif_up(netif) && esp_netif_get_ip_info(netif, &ip) == ESP_OK && ip.ip.addr != 0;
}

IPAddress WiFiClass::localIP(void)
{
    esp_netif_t *netif = sta_netif();
    esp_netif_ip_info_t ip = {};
    if (!netif || esp_netif_get_ip_info(netif, &ip) != ESP_OK) return IPAddress();
    return IPAddress(ip.ip.addr);
}

String WiFiClass::macAddress(void)
{
    uint8_t mac[6] = {};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char text[18];
    snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return String(text);
}

String WiFiClass::SSID(void)
{
    char ssid[33] = {};
    if (!eh_wifi_current(ssid, sizeof(ssid))) return String();
    return String(ssid);
}

String WiFiClass::SSID(uint8_t index)
{
    return index < s_scan_count ? String(s_scan[index].ssid) : String();
}

int16_t WiFiClass::scanNetworks(void)
{
    // Serialised with EspHub's connection attempts.
    int n = eh_wifi_scan(s_scan, sizeof(s_scan) / sizeof(s_scan[0]), 10000);
    s_scan_count = n > 0 ? n : 0;
    return n < 0 ? WIFI_SCAN_FAILED : (int16_t)n;
}

void WiFiClass::scanDelete(void)
{
    s_scan_count = 0;
}

void WiFiClass::onEvent(WiFiEventFuncCb callback, WiFiEvent_t event)
{
    wifi_events_start();
    if (s_handler_count >= sizeof(s_handlers) / sizeof(s_handlers[0])) return;
    s_handlers[s_handler_count++] = {callback, event};
    if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP && isConnected()) {
        WiFiEventInfo_t info;
        memset(&info, 0, sizeof(info));
        info.got_ip.esp_netif = sta_netif();
        esp_netif_get_ip_info(info.got_ip.esp_netif, &info.got_ip.ip_info);
        post_wifi_event(event, info, callback);
    }
}

bool WiFiClass::softAP(const char *ssid, const char *password)
{
    (void)password;
    ESP_LOGW(TAG, "SoftAP \"%s\" not started: Wi-Fi is set up through EspHub", ssid ? ssid : "");
    return false;
}

bool WiFiClass::softAPdisconnect(bool wifioff)
{
    (void)wifioff;
    return true;
}

// ------------------------------------------------------------------------------- WebServer ---

static const char *status_line(int code)
{
    switch (code) {
    case 200: return "200 OK";
    case 201: return "201 Created";
    case 204: return "204 No Content";
    case 400: return "400 Bad Request";
    case 404: return "404 Not Found";
    case 500: return "500 Internal Server Error";
    default: return "500 Internal Server Error";
    }
}

void WebServer::begin(void)
{
    if (_server) return;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = (uint16_t)_port;
    config.max_uri_handlers = kMaxRoutes;
    config.max_open_sockets = 5;
    config.lru_purge_enable = true;
    config.stack_size = 8192;  // Upstream's web task stack
    config.core_id = APP_CPU_NUM;
    esp_err_t err = httpd_start(&_server, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Web server on port %d: %s", _port, esp_err_to_name(err));
        _server = nullptr;
        return;
    }
    for (size_t i = 0; i < _route_count; ++i) {
        httpd_uri_t uri = {};
        uri.uri = _routes[i].uri;
        uri.method = _routes[i].method;
        uri.handler = dispatch;
        uri.user_ctx = this;
        httpd_register_uri_handler(_server, &uri);
    }
    httpd_register_err_handler(_server, HTTPD_404_NOT_FOUND, not_found);
    s_active_server = this;
}

void WebServer::close(void)
{
    if (!_server) return;
    httpd_stop(_server);
    _server = nullptr;
}

void WebServer::on(const char *uri, HTTPMethod method, THandlerFunction handler)
{
    if (_route_count >= kMaxRoutes) return;
    _routes[_route_count++] = {uri, method, handler, nullptr, nullptr};
}

void WebServer::serveStatic(const char *uri, fs::FS &fs, const char *path)
{
    if (_route_count >= kMaxRoutes) return;
    _routes[_route_count++] = {uri, HTTP_GET, nullptr, &fs, path};
}

WebServer *WebServer::s_active_server;

esp_err_t WebServer::dispatch(httpd_req_t *req)
{
    WebServer *self = (WebServer *)req->user_ctx;
    const Route *route = nullptr;
    size_t path_length = strcspn(req->uri, "?");  // req->uri carries the query string
    for (size_t i = 0; i < self->_route_count && !route; ++i) {
        const char *uri = self->_routes[i].uri;
        if (self->_routes[i].method == (HTTPMethod)req->method && strlen(uri) == path_length &&
            strncmp(uri, req->uri, path_length) == 0) {
            route = &self->_routes[i];
        }
    }
    if (!route) return httpd_resp_send_404(req);
    self->_req = req;
    self->_body = String();
    self->_body_read = false;
    self->_sent = false;
    if (route->fs) {
        fs::File file = route->fs->open(route->path, FILE_READ);
        if (file) {
            const char *type = strstr(route->path, ".html") ? "text/html" : "application/octet-stream";
            self->streamFile(file, type);
            file.close();
        } else {
            self->send(404, "text/plain", "FileNotFound");
        }
    } else {
        route->handler();
    }
    bool sent = self->_sent;
    self->_req = nullptr;
    // Arduino closes the connection when a handler sends nothing (upstream does on bad JSON).
    return sent ? ESP_OK : ESP_FAIL;
}

esp_err_t WebServer::not_found(httpd_req_t *req, httpd_err_code_t error)
{
    (void)error;
    WebServer *self = s_active_server;
    if (!self || !self->_not_found) return httpd_resp_send_404(req);
    self->_req = req;
    self->_body_read = false;
    self->_sent = false;
    self->_not_found();
    bool sent = self->_sent;
    self->_req = nullptr;
    return sent ? ESP_OK : ESP_FAIL;
}

String WebServer::arg(const char *name)
{
    if (!_req) return String();
    if (strcmp(name, "plain") == 0) {
        if (!_body_read) {
            _body_read = true;
            size_t length = _req->content_len;
            if (length > 0 && length <= 8192) {
                char *body = (char *)malloc(length + 1);
                size_t received = 0;
                while (body && received < length) {
                    int r = httpd_req_recv(_req, body + received, length - received);
                    if (r == HTTPD_SOCK_ERR_TIMEOUT) continue;
                    if (r <= 0) break;
                    received += (size_t)r;
                }
                if (body) {
                    body[received] = '\0';
                    _body = body;
                    free(body);
                }
            }
        }
        return _body;
    }
    char query[256];
    char value[128];
    if (httpd_req_get_url_query_str(_req, query, sizeof(query)) == ESP_OK &&
        httpd_query_key_value(query, name, value, sizeof(value)) == ESP_OK) {
        return String(value);
    }
    return String();
}

void WebServer::send(int code, const char *content_type, const String &content)
{
    if (!_req) return;
    httpd_resp_set_status(_req, status_line(code));
    httpd_resp_set_type(_req, content_type);
    httpd_resp_send(_req, content.c_str(), content.length());
    _sent = true;
}

size_t WebServer::streamFile(fs::File &file, const char *content_type)
{
    if (!_req) return 0;
    httpd_resp_set_type(_req, content_type);
    uint8_t chunk[1024];
    size_t total = 0;
    size_t n;
    while ((n = file.read(chunk, sizeof(chunk))) > 0) {
        if (httpd_resp_send_chunk(_req, (const char *)chunk, n) != ESP_OK) break;
        total += n;
    }
    httpd_resp_send_chunk(_req, nullptr, 0);
    _sent = true;
    return total;
}

// ------------------------------------------------------------------------------ HTTPClient ---

static esp_err_t http_event(esp_http_client_event_t *event)
{
    if (event->event_id == HTTP_EVENT_ON_DATA && event->user_data) {
        String *response = (String *)event->user_data;
        std::string chunk((const char *)event->data, (size_t)event->data_len);
        response->concat(chunk.c_str());
    }
    return ESP_OK;
}

bool HTTPClient::begin(const String &url)
{
    end();
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.timeout_ms = 5000;  // Arduino HTTPClient default
    config.event_handler = http_event;
    config.user_data = &_response;
    config.disable_auto_redirect = true;
    _client = esp_http_client_init(&config);
    return _client != nullptr;
}

void HTTPClient::addHeader(const String &name, const String &value)
{
    if (_client) esp_http_client_set_header((esp_http_client_handle_t)_client, name.c_str(), value.c_str());
}

int HTTPClient::sendRequest(const char *method, const uint8_t *payload, size_t size)
{
    if (!_client) return -1;
    esp_http_client_handle_t client = (esp_http_client_handle_t)_client;
    esp_http_client_method_t m = HTTP_METHOD_GET;
    if (strcmp(method, "POST") == 0) m = HTTP_METHOD_POST;
    else if (strcmp(method, "DELETE") == 0) m = HTTP_METHOD_DELETE;
    esp_http_client_set_method(client, m);
    if (payload && size) esp_http_client_set_post_field(client, (const char *)payload, (int)size);
    _response = String();
    esp_err_t err = esp_http_client_perform(client);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "HTTP %s failed: %s", method, esp_err_to_name(err));
        return -1;  // HTTPC_ERROR_CONNECTION_REFUSED
    }
    return esp_http_client_get_status_code(client);
}

void HTTPClient::end(void)
{
    if (_client) {
        esp_http_client_cleanup((esp_http_client_handle_t)_client);
        _client = nullptr;
    }
}

// ----------------------------------------------------------------------------- Preferences ---

bool Preferences::begin(const char *name, bool readOnly)
{
    if (_started) return false;
    _started = nvs_open(name, readOnly ? NVS_READONLY : NVS_READWRITE, &_handle) == ESP_OK;
    return _started;
}

void Preferences::end(void)
{
    if (!_started) return;
    nvs_close(_handle);
    _started = false;
}

uint32_t Preferences::getUInt(const char *key, uint32_t defaultValue)
{
    uint32_t value = defaultValue;
    if (_started) nvs_get_u32(_handle, key, &value);
    return value;
}

size_t Preferences::putUInt(const char *key, uint32_t value)
{
    if (!_started || nvs_set_u32(_handle, key, value) != ESP_OK || nvs_commit(_handle) != ESP_OK) return 0;
    return 4;
}

long Preferences::getLong(const char *key, long defaultValue)
{
    int32_t value = (int32_t)defaultValue;
    if (_started) nvs_get_i32(_handle, key, &value);
    return value;
}

size_t Preferences::putLong(const char *key, long value)
{
    if (!_started || nvs_set_i32(_handle, key, (int32_t)value) != ESP_OK || nvs_commit(_handle) != ESP_OK) return 0;
    return 4;
}

// -------------------------------------------------------------------------------------- FS ---

// Upstream data/ files the sketch reads, embedded with EMBED_FILES (see CMakeLists.txt).
#define ASSET(sym)                                                \
    extern "C" const uint8_t _binary_##sym##_start[] asm("_binary_" #sym "_start"); \
    extern "C" const uint8_t _binary_##sym##_end[] asm("_binary_" #sym "_end");
ASSET(ap_jpg)
ASSET(db_backup)
ASSET(db_json)
ASSET(done_jpg)
ASSET(ezdata_jpg)
ASSET(index_html)
ASSET(init_jpg)
ASSET(settings_jpg)
ASSET(settings1_jpg)
ASSET(web_jpg)
#undef ASSET

struct Asset {
    const char *path;
    const uint8_t *start;
    const uint8_t *end;
};
#define ASSET_ENTRY(path, sym) {path, _binary_##sym##_start, _binary_##sym##_end}
static const Asset s_assets[] = {
    ASSET_ENTRY("/ap.jpg", ap_jpg),
    ASSET_ENTRY("/db.backup", db_backup),
    ASSET_ENTRY("/db.json", db_json),
    ASSET_ENTRY("/done.jpg", done_jpg),
    ASSET_ENTRY("/ezdata.jpg", ezdata_jpg),
    ASSET_ENTRY("/init.jpg", init_jpg),
    ASSET_ENTRY("/settings.jpg", settings_jpg),
    ASSET_ENTRY("/settings1.jpg", settings1_jpg),
    ASSET_ENTRY("/web.jpg", web_jpg),
    ASSET_ENTRY("/www/index.html", index_html),
};
#undef ASSET_ENTRY

namespace fs {

struct FileImpl {
    FILE *fp = nullptr;
    DIR *dir = nullptr;
    const uint8_t *data = nullptr;
    size_t size = 0;
    size_t pos = 0;
    std::string path;  // as the sketch names it, e.g. "/db.json"
    std::string full;  // VFS path
    std::string base;
    ~FileImpl()
    {
        if (fp) fclose(fp);
        if (dir) closedir(dir);
    }
};

static const char *basename_of(const std::string &path)
{
    size_t slash = path.rfind('/');
    return slash == std::string::npos ? path.c_str() : path.c_str() + slash + 1;
}

static std::shared_ptr<FileImpl> open_impl(const std::string &base, const char *path, const char *mode)
{
    auto impl = std::make_shared<FileImpl>();
    impl->base = base;
    impl->path = path;
    if (impl->path.empty() || impl->path[0] != '/') impl->path = "/" + impl->path;
    impl->full = base + (impl->path == "/" ? std::string() : impl->path);
    if (mode[0] != 'r') {
        impl->fp = fopen(impl->full.c_str(), mode);
        return impl->fp ? impl : nullptr;
    }
    struct stat st;
    if (stat(impl->full.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
        impl->dir = opendir(impl->full.c_str());
        return impl->dir ? impl : nullptr;
    }
    if (impl->path == "/") {
        impl->dir = opendir(impl->full.c_str());
        return impl->dir ? impl : nullptr;
    }
    impl->fp = fopen(impl->full.c_str(), "r");
    if (impl->fp) {
        if (fstat(fileno(impl->fp), &st) == 0) impl->size = (size_t)st.st_size;
        return impl;
    }
    for (const Asset &asset : s_assets) {
        if (impl->path == asset.path) {
            impl->data = asset.start;
            impl->size = (size_t)(asset.end - asset.start);
            if (strstr(asset.path, ".json") || strstr(asset.path, ".backup") || strstr(asset.path, ".html")) {
                // EMBED_TXTFILES-style NUL terminator is not part of the file.
                if (impl->size && impl->data[impl->size - 1] == '\0') impl->size--;
            }
            return impl;
        }
    }
    return nullptr;
}

File::operator bool() const
{
    return _impl && (_impl->fp || _impl->dir || _impl->data);
}

size_t File::write(const uint8_t *data, size_t size)
{
    if (!_impl || !_impl->fp) return 0;
    return fwrite(data, 1, size, _impl->fp);
}

int File::available(void)
{
    if (!_impl) return 0;
    if (_impl->data) return (int)(_impl->size - _impl->pos);
    if (!_impl->fp) return 0;
    long at = ftell(_impl->fp);
    return at < 0 || (size_t)at >= _impl->size ? 0 : (int)(_impl->size - (size_t)at);
}

int File::read(void)
{
    uint8_t c;
    return read(&c, 1) == 1 ? c : -1;
}

size_t File::read(uint8_t *buffer, size_t size)
{
    if (!_impl) return 0;
    if (_impl->data) {
        size_t n = std::min(size, _impl->size - _impl->pos);
        memcpy(buffer, _impl->data + _impl->pos, n);
        _impl->pos += n;
        return n;
    }
    return _impl->fp ? fread(buffer, 1, size, _impl->fp) : 0;
}

bool File::seek(uint32_t pos, SeekMode mode)
{
    if (!_impl) return false;
    if (_impl->data) {
        long target = mode == SeekSet ? (long)pos : mode == SeekCur ? (long)_impl->pos + (int32_t)pos : (long)_impl->size + (int32_t)pos;
        if (target < 0 || (size_t)target > _impl->size) return false;
        _impl->pos = (size_t)target;
        return true;
    }
    return _impl->fp && fseek(_impl->fp, mode == SeekCur ? (long)(int32_t)pos : (long)pos, mode) == 0;
}

size_t File::position(void) const
{
    if (!_impl) return 0;
    if (_impl->data) return _impl->pos;
    return _impl->fp ? (size_t)ftell(_impl->fp) : 0;
}

size_t File::size(void) const
{
    return _impl ? _impl->size : 0;
}

void File::close(void)
{
    _impl.reset();
}

const char *File::name(void) const
{
    return _impl ? basename_of(_impl->path) : "";
}

const char *File::path(void) const
{
    return _impl ? _impl->path.c_str() : "";
}

bool File::isDirectory(void) const
{
    return _impl && _impl->dir;
}

File File::openNextFile(const char *mode)
{
    if (!_impl || !_impl->dir) return File();
    struct dirent *entry;
    while ((entry = readdir(_impl->dir)) != nullptr) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        std::string child = (_impl->path == "/" ? std::string() : _impl->path) + "/" + entry->d_name;
        return File(open_impl(_impl->base, child.c_str(), mode));
    }
    return File();
}

File FS::open(const char *path, const char *mode)
{
    return File(open_impl(_base, path, mode));
}

bool FS::exists(const char *path)
{
    return (bool)open(path, FILE_READ);
}

#define LITTLEFS_LABEL "data"

bool LittleFSFS::begin(bool formatOnFail)
{
    esp_vfs_littlefs_conf_t config = {};
    config.base_path = _base;
    config.partition_label = LITTLEFS_LABEL;
    config.format_if_mount_failed = formatOnFail;
    esp_err_t err = esp_vfs_littlefs_register(&config);
    if (err == ESP_ERR_INVALID_STATE) return true;  // already mounted
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "LittleFS on partition \"%s\": %s", LITTLEFS_LABEL, esp_err_to_name(err));
        return false;
    }
    return true;
}

bool LittleFSFS::format(void)
{
    return esp_littlefs_format(LITTLEFS_LABEL) == ESP_OK;
}

size_t LittleFSFS::totalBytes(void)
{
    size_t total = 0, used = 0;
    esp_littlefs_info(LITTLEFS_LABEL, &total, &used);
    return total;
}

size_t LittleFSFS::usedBytes(void)
{
    size_t total = 0, used = 0;
    esp_littlefs_info(LITTLEFS_LABEL, &total, &used);
    return used;
}

}  // namespace fs

fs::LittleFSFS LittleFS;
