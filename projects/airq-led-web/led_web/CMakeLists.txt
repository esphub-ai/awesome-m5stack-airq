idf_component_register(
    SRCS led_board.cpp led_logic.c led_screen.cpp led_web_app.c
    INCLUDE_DIRS include
    EMBED_TXTFILES web_ui.html
    REQUIRES eh_agent esp_http_server
    PRIV_REQUIRES esp_driver_gpio esp_event esp_netif esp_timer json nvs_flash)

# M5Unified's begin() is inline in its header and needs the same fixed board as the
# M5Unified and M5GFX libraries (common/app/CMakeLists.txt).
if(EH_M5_BOARD_ID)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE BOARD_ID=${EH_M5_BOARD_ID})
endif()
