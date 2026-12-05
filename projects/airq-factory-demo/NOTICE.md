# Notice

This project builds M5Stack's Air Quality factory demo from its original source.

- Upstream: [m5stack/AirQUserDemo](https://github.com/m5stack/AirQUserDemo), commit
  `a76f76a72fa107519c81606b77048754a91b7ce6`, repository root (the sketch, its sources and `data/`).
- License: MIT, Copyright (c) 2023 M5Stack.
- The source is downloaded at build time (GitHub tarball, SHA-256 checked) and is not copied into
  this repository. `esphub.patch` is the only change to it; see the project README for the list.

Libraries from upstream's `platformio.ini`, downloaded at the release commits pinned in
`airq_factory/CMakeLists.txt` (each tarball SHA-256 checked):

| Library | Version | License |
|---|---|---|
| [Sensirion Core](https://github.com/Sensirion/arduino-core) | 0.7.3 | BSD-3-Clause, Copyright (c) 2020, Sensirion AG |
| [Sensirion I2C SEN5X](https://github.com/Sensirion/arduino-i2c-sen5x) | 0.3.0 | BSD-3-Clause, Copyright (c) 2021, Sensirion AG |
| [Sensirion I2C SCD4x](https://github.com/Sensirion/arduino-i2c-scd4x) | 0.4.0 | BSD-3-Clause, Copyright (c) 2021, Sensirion AG |
| [I2C BM8563 RTC](https://github.com/tanakamasayuki/I2C_BM8563) | 1.0.4 | CC0-1.0 |
| [OneButton](https://github.com/mathertel/OneButton) | 2.6.2 | BSD, Copyright (c) 2005-2014 Matthias Hertel |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) | 6.21.6 | MIT, Copyright (c) 2014-2026 Benoit Blanchon |

M5GFX, M5Unified and joltwallet/littlefs come from the ESP-IDF component registry
(`idf_component.yml`). The Arduino compatibility layer in `airq_factory/compat/` is new code for
this port (MIT).
