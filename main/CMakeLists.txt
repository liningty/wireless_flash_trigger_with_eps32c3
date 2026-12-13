idf_component_register(
    SRCS "main.c" "trigger.c" "board_ui.c" "board_io.c" "board_view.c" "speaker.c" "web_ui.c" "settings.c"
    EMBED_TXTFILES "panel.html"
    PRIV_REQUIRES driver esp_lcd esp_timer esp_wifi esp_event esp_netif
                  esp_http_server nvs_flash json efuse es8311
)
