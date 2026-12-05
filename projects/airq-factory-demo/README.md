# AirQ Factory Demo

M5Stack's factory demo for the [M5Stack Air Quality](https://shop.m5stack.com/products/air-quality-kit-w-m5stamps3-sen55-scd40)
([m5stack/AirQUserDemo](https://github.com/m5stack/AirQUserDemo) at `a76f76a7`), built with
ESP-IDF 5.5.4 and the EspHub SDK. The upstream sketch is a PlatformIO/Arduino project; here the
unchanged sketch sources and the Arduino libraries it lists are compiled on ESP-IDF over a small
Arduino compatibility layer (`airq_factory/compat/`), so the screens, web page and EzData upload
are M5Stack's own code.

![Main screen](images/cover.png)

## Use

- **Main screen**: time and date, SCD40 CO2/temperature/humidity, SEN55 PM1.0/2.5/4.0/10,
  temperature, humidity, VOC and NOx, battery voltage, the time to the next refresh, the nickname
  and the EzData upload status. It refreshes and uploads every interval (1 minute by default).
- **Button A**: the EzData page with a QR code of the device's EzData monitor; A again to go back.
- **Button B**: settings (device ID, Wi-Fi, interval). There, hold A for 5 s to switch the buzzer
  on or off, hold B for 5 s to factory-reset, or press B for the setup page.
- **Setup page**: the screen shows the device address and its QR code. Open
  `http://<device-ip>/` on the same network, or `https://<device-slug>.esphub.sh` from anywhere
  (EspHub tunnel, signed in with the account that owns the device), to set the nickname,
  refresh interval, time zone, NTP servers, EzData token and Wi-Fi. Press A to leave.
- **EzData**: readings upload to M5Stack EzData; create an EzData account to view them.

## Differences from the factory firmware

- **Wi-Fi**: EspHub manages Wi-Fi (`eh_manage_wifi()` runs before the sketch). There is no
  SoftAP: the setup page is served on the station address and through the EspHub tunnel, and the
  setup screen shows that address (or "no Wi-Fi" while offline). Networks entered on the web page
  are saved in EspHub with `eh_wifi_add()` and used when the current network is unavailable
  (EspHub doesn't drop a working connection); the Wi-Fi list comes from EspHub's scan.
- **Power**: upstream powers off about 10 s after showing the readings and wakes on the RTC alarm,
  so it is offline most of the time. This port stays on and online by default (screen refresh and
  upload every interval, as upstream does on each wake). To restore the original behaviour, run
  `airq sleep on` in the EspHub console (`airq sleep off` to undo; kept across restarts). EspHub
  can't reach the AirQ while it sleeps. Power-key, shutdown and reset handling are unchanged.
- **Storage**: upstream's `data/` files (screens, `db.json`, web page) are built into the app and
  read as LittleFS fallbacks, because EspHub installs only the app. Settings are written to
  LittleFS on the `data` partition, which is formatted on first start if it holds another file
  system.
- **Fixes in `esphub.patch`** (besides the Wi-Fi and power changes above):
  - an SCD40 error at boot no longer returns from `setup()` before the buttons are created;
  - `/api/v1/status` reported SCD40 temperature and humidity swapped (and unset on errors);
  - `/api/v1/wifi_connect` without a password dereferenced NULL and every call leaked its JSON;
  - the EzData page redrew the e-ink on every loop after the EzData token changed.
- **Libraries**: the versions PlatformIO resolved for upstream's ranges when it was committed
  (see `NOTICE.md`); M5GFX 0.3.0 and M5Unified from the repository's common template.

## Build

```bash
python3 scripts/build.py --board m5stack/airq --project airq-factory-demo --version 0.1.0 --out dist
```

The build downloads the sketch and libraries at pinned commits (SHA-256 checked) and applies
`esphub.patch`. App size: about 2.4 MiB of the 4 MiB slot.

Not tested on hardware yet; checked in a host simulation of the firmware (see the pull request).
