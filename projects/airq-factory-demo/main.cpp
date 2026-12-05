// SPDX-License-Identifier: MIT
#include <string.h>

#include "eh_agent.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

// M5Stack's AirQUserDemo sketch, built from airq_factory.
void setup();
void loop();

static const char *TAG = "main";

// Upstream powers off 10 s after showing the readings and wakes on the RTC alarm, so the
// AirQ is offline most of the time. Here that is opt-in: "airq sleep on" (kept in NVS).
static bool s_power_save;

bool airqPowerSave()
{
    return s_power_save;
}

static void save_power_save(bool on)
{
    nvs_handle_t nvs;
    if (nvs_open("airq", NVS_READWRITE, &nvs) != ESP_OK) return;
    nvs_set_u8(nvs, "power_save", on ? 1 : 0);
    nvs_commit(nvs);
    nvs_close(nvs);
}

static void load_power_save(void)
{
    nvs_handle_t nvs;
    uint8_t on = 0;
    if (nvs_open("airq", NVS_READONLY, &nvs) == ESP_OK) {
        nvs_get_u8(nvs, "power_save", &on);
        nvs_close(nvs);
    }
    s_power_save = on != 0;
}

static int cmd_airq(int argc, char **argv, eh_out_t *out)
{
    if (argc == 3 && strcmp(argv[1], "sleep") == 0 && (strcmp(argv[2], "on") == 0 || strcmp(argv[2], "off") == 0)) {
        s_power_save = strcmp(argv[2], "on") == 0;
        save_power_save(s_power_save);
        ESP_LOGI(TAG, "Power save %s", s_power_save ? "on" : "off");
    } else if (!(argc == 1 || (argc == 2 && strcmp(argv[1], "sleep") == 0))) {
        eh_outf(out, "usage: airq [sleep [on|off]]\n");
        return 1;
    }
    eh_outf(out, "sleep %s: %s\n", s_power_save ? "on" : "off",
            s_power_save ? "powers off 10 s after the readings and wakes on the RTC (offline meanwhile)"
                         : "stays on and online, refreshing at the sleep interval");
    return 0;
}

// Arduino-ESP32 runs setup() and loop() in "loopTask" on the application core.
static void loop_task(void *arg)
{
    (void)arg;
    setup();

    // Serve the setup page at https://<device-slug>.esphub.sh as well as on the LAN. The AirQ
    // has no PSRAM, so the tunnel reserves ~47 KiB of internal RAM; it starts after the
    // sketch has allocated its screen buffers.
    eh_tunnel_config_t tunnel = EH_TUNNEL_CONFIG_NO_PSRAM();
    esp_err_t err = eh_tunnel_enable(&tunnel);
    if (err != ESP_OK) ESP_LOGE(TAG, "esphub.sh tunnel disabled, LAN only: %s", esp_err_to_name(err));

    for (;;) {
        loop();
    }
}

extern "C" void app_main(void)
{
    ESP_ERROR_CHECK(eh_agent_start());
    load_power_save();
    if (eh_cmd_register("airq", "AirQ power save: airq [sleep [on|off]]", cmd_airq) != ESP_OK) {
        ESP_LOGE(TAG, "airq command not registered");
    }
    // The sketch's SoftAP setup is replaced: EspHub joins its saved networks.
    ESP_ERROR_CHECK(eh_manage_wifi());
    xTaskCreatePinnedToCore(loop_task, "loopTask", 8192, nullptr, 1, nullptr, 1);
}
