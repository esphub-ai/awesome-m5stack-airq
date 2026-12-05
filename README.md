# Awesome M5Stack Air Quality

EspHub firmware projects for the [M5Stack Air Quality](https://shop.m5stack.com/products/air-quality-kit-w-m5stamps3-sen55-scd40) (`m5stack/airq`, ESP32-S3, 8 MiB quad-SPI Flash, `esp32s3-8mb` bootloader, `m5_board_id: 15`), built with ESP-IDF 5.5.4 and [EspHub SDK](https://github.com/esphub-ai/esphub-sdk).

Every project links `eh_agent` via CMake `FetchContent` at the tag pinned in `sdk.version` and publishes OTA-ready `app.bin` releases to [EspHub](https://esphub.ai) through the `/v1/projects` API.

## On EspHub

[EspHub](https://esphub.ai) gives coding agents such as Claude Code, Codex, and Cursor MCP tools to build, wirelessly OTA-flash, roll back, and remotely access ESP32 boards. The projects in this repository are published to the EspHub catalog and can be installed over the air.

- **Board pages:** [M5Stack Air Quality](https://esphub.ai/boards/m5stack/airq)
- **Project pages:** [AirQ Factory Demo](https://esphub.ai/projects/airq-factory-demo) · [AirQ LED Web](https://esphub.ai/projects/airq-led-web)
- **Compare:** [ESP32-S3 boards with display](https://esphub.ai/boards/best/esp32-s3-display) · [ESP32 e-paper boards](https://esphub.ai/boards/best/esp32-epaper) · [Battery-powered ESP32 boards](https://esphub.ai/boards/best/esp32-battery)
- **Browse:** [All M5Stack boards](https://esphub.ai/boards/m5stack) · [All ESP32 boards](https://esphub.ai/boards) · [All projects](https://esphub.ai/projects)

## Projects (2)

Projects here are native ESP-IDF apps. The one exception is M5Stack's factory demo, an Arduino
sketch built on ESP-IDF over a small Arduino compatibility layer (approved as a one-off port).

| Project | Description | EspHub Project ID |
|---|---|---|
| [AirQ Factory Demo](projects/airq-factory-demo) | Port of M5Stack's factory demo [m5stack/AirQUserDemo](https://github.com/m5stack/AirQUserDemo) (`a76f76a7`): SCD40 and SEN55 readings on the e-ink screen, EzData upload, setup web page on the LAN or `esphub.sh`; stays online unless `airq sleep on` | `b6069794-6af1-4325-a98a-2bc38a189dfe` |
| [AirQ LED Web](projects/airq-led-web) | RGB LED effects from buttons A/B, a web page (LAN or `esphub.sh`) and EspHub; the e-ink screen shows the settings and the web address | `a2cdc936-f2df-4cbc-aeaf-aeb730d4a851` |

## Layout

```text
awesome-m5stack-airq/
├── common/
│   ├── app/              # Shared ESP-IDF CMake template (FetchContent esphub-sdk + M5Unified)
│   └── partitions/       # 8 MiB EspHub partition table matching esp32s3-8mb
├── projects/
│   └── <slug>/
│       ├── project.json  # EspHub project UUID, name, description, boards, upstream, optional images
│       └── main.cpp      # Application entrypoint calling eh_agent_start()
├── scripts/
│   ├── build.py          # Build one or all projects and validate app.bin headers
│   ├── plan.mjs          # Incremental CI planner and shard splitter
│   ├── publish.mjs       # Sync metadata & publish releases via /v1/projects
│   └── validate.mjs      # Validate project manifests, entrypoints, and images
└── sdk.version           # Pinned esphub-ai/esphub-sdk git tag
```

## Build locally

With ESP-IDF v5.5.4 sourced (or inside `espressif/idf:v5.5.4`):

```bash
python3 scripts/build.py --board m5stack/airq --project <slug> --version 0.1.0 --out dist
python3 scripts/build.py --board m5stack/airq --all --version 0.1.0 --out dist
```

`CMakeLists.txt` automatically fetches `esphub-ai/esphub-sdk` at the tag in `sdk.version`. Set `EH_SDK_DIR=/path/to/eh_agent` to build against a local checkout.

## Publishing to EspHub

Configure the repository secret `ESPHUB_API_KEY` (your Clerk personal API key `ak_...`) in GitHub Actions. On merges to `main`, `v*` tags, or manual workflow dispatch:

1. `npm run validate` and `npm test` check all manifests and publishing logic.
2. Changed projects compile in `espressif/idf:v5.5.4` with `sccache`, verifying ESP32-S3 headers, `app_elf_sha256`, `EH_SDK_VERSION`, and the 4 MiB `app` slot limit.
3. `scripts/publish.mjs sync` updates project metadata and any preview images via `PUT /v1/projects/:id`.
4. `scripts/publish.mjs release` uploads `app.bin` to presigned R2 staging via `POST /v1/uploads` and creates an immutable release via `POST /v1/projects/:id/releases`.

To onboard a new project locally without an `id`, create `projects/<slug>/project.json` + `main.cpp` and run:

```bash
ESPHUB_API_KEY=ak_... node scripts/publish.mjs register --project <slug>
```

## Return to EspHub Bootloader

Hold the listed button while powering on the board. Keep it pressed until the application samples it at startup.

| Board | Button |
|---|---|
| `m5stack/airq` | BtnB |

For an in-app **Return to EspHub Bootloader** action, include `eh_agent.h` and call `eh_enter_bootloader()` after `eh_agent_start()` succeeds. The device restarts on success. If the call returns an error, report it in the application.
