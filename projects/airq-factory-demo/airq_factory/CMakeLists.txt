# Build M5Stack's AirQUserDemo (PlatformIO + Arduino-ESP32 2.0.14) as ESP-IDF code. The sketch and
# the Arduino libraries it lists in platformio.ini are downloaded at pinned commits and checked
# against SHA-256 digests; esphub.patch is the only change to upstream source. compat/ implements
# the Arduino-ESP32 calls they make (GPIO, LEDC, ADC, Wire, WiFi, WebServer, HTTPClient,
# Preferences, LittleFS) on ESP-IDF.
set(upstream_commit a76f76a72fa107519c81606b77048754a91b7ce6)
set(upstream_sha256 8292a646e2edce83032c722677506a6e3f1a1aa95df805f4d8830cbdeaf172e1)
# The newest releases in platformio.ini's lib_deps ranges when upstream committed (2026-10-29):
# name, GitHub repository, commit of the release tag, SHA-256 of the GitHub tarball.
set(libraries
    # Sensirion Core 0.7.3 (required by SEN5X and SCD4x)
    sensirion_core Sensirion/arduino-core 6c087aae9e11c66e2b01a0c79d9f1632e1821b65
        daa11b6c3f5692ed6fb5aa4511f6c1ddd46c546573fef38c74a773915f484548
    # Sensirion I2C SEN5X 0.3.0
    sen5x Sensirion/arduino-i2c-sen5x 14a81f8a1f61f52654c1c6c3268e749c1db6ecda
        ac79770ccafe7a7f38de90ce33fa0578ff73843a058c9e14a28f89c4a47ae1f6
    # Sensirion I2C SCD4x 0.4.0
    scd4x Sensirion/arduino-i2c-scd4x d2715e117e2ea2dbf4bf153211116a25d9aebee1
        05082dfe4acd4d04063debd9e053a679cd281d565591b7ca8b0b196f64b756b1
    # I2C BM8563 RTC 1.0.4
    bm8563 tanakamasayuki/I2C_BM8563 6d4ec38b6a1135e1b8c79852e579669d9f9c14b8
        41050a38235b1448f360331c7f07a8511c20e6ae375fb481c9b6fefe19da281c
    # OneButton 2.6.2
    onebutton mathertel/OneButton 9489276d30fd490bd3dd41ea49e15e6653a89e08
        4d5ce63becedce1e3c331ec2ea463b839d7476443a6cf6a196211e640af77631
    # ArduinoJson 6.21.6
    arduinojson bblanchon/ArduinoJson 0b03321ed33fa6965114424fbb023260120c856b
        a103d16aa6900c127889c2d2b53e04c867ba9b1404f710ef0489075df8b9d648)

function(airq_fetch name repository commit sha256 destination)
    set(archive "${CMAKE_BINARY_DIR}/airq_downloads/${name}.tar.gz")
    file(DOWNLOAD "https://codeload.github.com/${repository}/tar.gz/${commit}" "${archive}"
        EXPECTED_HASH SHA256=${sha256} TLS_VERIFY ON)
    set(extract "${CMAKE_BINARY_DIR}/airq_downloads/${name}")
    file(REMOVE_RECURSE "${extract}")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${extract}")
    file(GLOB top "${extract}/*")
    file(RENAME "${top}" "${destination}")
endfunction()

if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    set(patch "${CMAKE_CURRENT_LIST_DIR}/../esphub.patch")
    file(SHA256 "${patch}" patch_sha256)
    set(root "${CMAKE_BINARY_DIR}/airq_upstream")
    set(sketch "${root}/AirQUserDemo")
    set(stamp "${root}/.patched-${patch_sha256}")
    if(NOT EXISTS "${stamp}")
        file(REMOVE_RECURSE "${root}")
        file(MAKE_DIRECTORY "${root}")
        airq_fetch(AirQUserDemo m5stack/AirQUserDemo ${upstream_commit} ${upstream_sha256} "${sketch}")
        set(pending ${libraries})
        while(pending)
            list(POP_FRONT pending name repository commit sha256)
            airq_fetch(${name} ${repository} ${commit} ${sha256} "${root}/${name}")
        endwhile()
        find_package(Git REQUIRED)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" apply --no-index --whitespace=nowarn "${patch}"
            WORKING_DIRECTORY "${sketch}"
            COMMAND_ERROR_IS_FATAL ANY)
        file(TOUCH "${stamp}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${patch}")
    # Arduino compiles a sketch as C++ and declares its functions ahead of the first definition.
    file(READ "${sketch}/AirQUserDemo.ino" ino)
    string(FIND "${ino}" "void setup() {" first_definition)
    if(first_definition LESS 0)
        message(FATAL_ERROR "setup() not found in AirQUserDemo.ino")
    endif()
    string(SUBSTRING "${ino}" 0 ${first_definition} ino_head)
    string(SUBSTRING "${ino}" ${first_definition} -1 ino_tail)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/AirQUserDemo.cpp"
        "${ino_head}#include \"sketch_prototypes.h\"\n${ino_tail}")

    # The I2C half of Sensirion Core (the SHDLC sources need a UART Stream).
    set(sensirion_core_sources
        "${root}/sensirion_core/src/SensirionCrc.cpp" "${root}/sensirion_core/src/SensirionErrors.cpp"
        "${root}/sensirion_core/src/SensirionI2CCommunication.cpp"
        "${root}/sensirion_core/src/SensirionI2CTxFrame.cpp" "${root}/sensirion_core/src/SensirionRxFrame.cpp")
    set(sources
        "${CMAKE_CURRENT_BINARY_DIR}/AirQUserDemo.cpp"
        "${sketch}/AppWeb.cpp"
        "${sketch}/DataBase.cpp"
        "${sketch}/EzData.cpp"
        "${sketch}/MainAppView.cpp"
        "${sketch}/Sensor.cpp"
        ${sensirion_core_sources}
        "${root}/sen5x/src/SensirionI2CSen5x.cpp"
        "${root}/scd4x/src/SensirionI2CScd4x.cpp"
        "${root}/bm8563/src/I2C_BM8563.cpp"
        "${root}/onebutton/src/OneButton.cpp"
        compat/arduino_compat.cpp)
    set(includes compat "${sketch}" "${root}/sensirion_core/src" "${root}/sen5x/src" "${root}/scd4x/src"
        "${root}/bm8563/src" "${root}/onebutton/src" "${root}/arduinojson/src")
    # The data/ files the sketch reads from LittleFS, built into the app (compat/FS.h).
    set(data "${sketch}/data")
    set(embedded
        "${data}/ap.jpg" "${data}/db.backup" "${data}/db.json" "${data}/done.jpg" "${data}/ezdata.jpg"
        "${data}/init.jpg" "${data}/settings.jpg" "${data}/settings1.jpg" "${data}/web.jpg"
        "${data}/www/index.html")
endif()

idf_component_register(
    SRCS ${sources}
    PRIV_INCLUDE_DIRS ${includes}
    EMBED_FILES ${embedded}
    PRIV_REQUIRES eh_agent esp_adc esp_driver_gpio esp_driver_i2c esp_driver_ledc esp_event esp_http_client
        esp_http_server esp_netif esp_timer esp_wifi json lwip nvs_flash m5stack__m5gfx m5stack__m5unified
        joltwallet__littlefs)

if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE
        ARDUINOJSON_ENABLE_ARDUINO_STRING=1
        ARDUINOJSON_ENABLE_ARDUINO_STREAM=0
        ARDUINOJSON_ENABLE_ARDUINO_PRINT=0
        ARDUINOJSON_ENABLE_PROGMEM=0)
    # M5Unified's header is inline and needs the board the M5Unified library was built for.
    if(EH_M5_BOARD_ID)
        target_compile_definitions(${COMPONENT_LIB} PRIVATE BOARD_ID=${EH_M5_BOARD_ID})
    endif()
    # Under Arduino, M5Unified.h includes Arduino.h; MainAppView and OneButton rely on that.
    target_compile_options(${COMPONENT_LIB} PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:-include;${CMAKE_CURRENT_LIST_DIR}/compat/Arduino.h>"
        -Wno-error=format
        -Wno-error=deprecated-declarations
        -Wno-error=missing-field-initializers
        -Wno-error=maybe-uninitialized
        -Wno-error=unused-variable
        -Wno-error=unused-but-set-variable
        -Wno-error=unused-function
        -Wno-error=sign-compare
        -Wno-error=reorder
        -Wno-error=char-subscripts)
endif()
