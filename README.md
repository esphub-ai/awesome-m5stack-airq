# Awesome M5Stack Air Quality

EspHub firmware projects for the [M5Stack Air Quality](https://shop.m5stack.com/products/air-quality-kit-w-m5stamps3-sen55-scd40) (`m5stack/airq`, ESP32-S3, 8 MiB quad-SPI Flash, `esp32s3-8mb` bootloader, `m5_board_id: 15`), built with ESP-IDF 5.5.4 and [EspHub SDK](https://github.com/esphub-ai/esphub-sdk).

Every project links `eh_agent` via CMake `FetchContent` at the tag pinned in `sdk.version` and publishes OTA-ready `app.bin` releases to [EspHub](https://esphub.ai) through the `/v1/projects` API.

## Projects

| Project | Description | EspHub Project ID |
|---|---|---|
| [`hello-display`](projects/hello-display) | Show Hello World on the e-paper display and serial console | `c7ec1be1-859f-4080-a7ad-f62b9f79a4c5` |
| [`display`](projects/display) | Continuously draw random circles and rectangles on the e-paper screen | `b036a632-ef43-4d4e-ab7c-5eb59a8ff64e` |
| [`button`](projects/button) | Report clicks on AirQ buttons A and B to the e-paper display and serial console | `27c977cb-512b-4fd8-902e-9b961d951833` |
| [`buzzer`](projects/buzzer) | Display the song title and play Twinkle Twinkle Little Star on the GPIO9 buzzer | `403f5b70-468a-4206-bba8-15f940595fae` |
| [`battery`](projects/battery) | Measure the AirQ battery on GPIO14 and refresh its voltage on the e-paper display | `4117d3ce-3492-490c-884a-4acf0a8e0ffc` |
| [`scd40`](projects/scd40) | Show CO₂, temperature and humidity from the AirQ onboard SCD40 sensor | `1a47f426-8cc3-4b2f-a01d-bba0ae5afc7f` |
| [`sen55`](projects/sen55) | Display particulate matter, humidity, temperature, VOC and NOx from the AirQ SEN55 | `e8066d33-5528-46af-90a9-cd2763e2f9bc` |
| [`wakeup`](projects/wakeup) | Enter deep sleep with button A and display the timer wakeup after five seconds | `093261a2-658d-4b97-9496-87e0cbd7714f` |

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
python3 scripts/build.py --board m5stack/airq --project hello-display --version 0.1.0 --out dist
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
