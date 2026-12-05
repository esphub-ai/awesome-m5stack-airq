# AirQ LED Web

Control the RGB LED of an M5Stack Air Quality from its two top buttons, a web page or EspHub. The LED is the WS2812B-2020 on the Stamp-S3A module, visible on the front of the case. The 1.54" e-ink screen shows the current effect, color and brightness, the EspHub connection and the web address with a QR code.

## Buttons

| Action | Result |
|---|---|
| Click A | Next effect: Rainbow, Breathe, Solid, Blink, Candle, Off |
| Hold A for 0.7 s | Next palette color. Rainbow, Candle and Off switch to Solid so the color shows. |
| Click B | Next brightness step: 10, 30, 60, 100 % |
| Hold B while powering on | Return to the EspHub Bootloader (repository README) |

Settings are saved 2 s after the last change and restored at boot.

## E-ink screen

The screen does not animate. It is redrawn 1.5 s after the last change, at most every 3 s, with a partial refresh. Every 30th refresh, and one 10 minutes after the last partial refresh, is a full refresh that clears ghosting. The QR code opens `http://<device-ip>/`.

## Web page

- LAN: `http://<device-ip>/`, shown on the screen once Wi-Fi is up.
- Anywhere: `https://<device-slug>.esphub.sh` through the EspHub tunnel, signed in with the EspHub account that owns the device. The AirQ has no PSRAM, so the tunnel reserves about 47 KiB of internal RAM at boot (`EH_TUNNEL_CONFIG_NO_PSRAM()`).

The page polls the device every 2 s, so button presses show up in the browser.

### API

| Method | Path | Body | Response |
|---|---|---|---|
| `GET` | `/api/state` | | Status JSON |
| `POST` | `/api/state` | `{"effect":"solid","color":"#00ff88","brightness":50}` or `{"next":"effect"}` / `{"next":"color"}` / `{"next":"brightness"}`. Absent fields are kept. | Status JSON, or `400` with `{"ok":false,"error":...}` |

Status JSON: `{"board":"AirQ","effect":"solid","effects":[...],"palette":[...],"color":"#00ff88","brightness":50,"ip":"192.168.1.42","hub":true}`.

## EspHub

- `devices_send` payloads: `"status"`, `"next"`, or the same object as `POST /api/state`. A message with an ID gets the status JSON as its reply (read it with `logs_read`).
- Console command: `led [status|next|effect <name>|color <#rrggbb|next>|brightness <0..100|next>]`.
- Every change is logged with `ESP_LOGI` and sent as an `led_state` event with its source (`button`, `web`, `esphub` or `command`).

## Hardware

| Function | GPIO | Source |
|---|---|---|
| RGB LED data (WS2812B-2020) | 21 | M5Unified `board_M5AirQ` RGB LED pin; Stamp-S3A docs |
| RGB LED power switch | 38, high = on | [Air Quality v1.1 docs](https://docs.m5stack.com/en/core/Air_Quality_v1.1), "RGB LED Power Supply"; Stamp-S3A FAQ |
| Button A / Button B | 0 / 8, low = pressed | Air Quality v1.1 docs, PinMap "Input Interaction" |
| E-ink GDEY0154D67, 200x200 | BUSY 1, RST 2, DC 3, CS 4, SCK 5, MOSI 6 | Air Quality v1.1 docs, PinMap "Display"; driven by M5GFX |
| Battery power hold | 46 | Air Quality v1.1 docs, "Power On/Off"; set by M5Unified |

The first Air Quality uses a Stamp-S3, which powers the LED directly and leaves GPIO38 unconnected, so the same firmware runs on both versions. The SEN55, SCD40, RTC and buzzer are not used.
