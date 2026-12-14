idf_component_register(
    SRCS "main.c" "settings.c" "rf_link.c" "hotshoe.c" "console.c"
         "board_ui.c" "ui_view.c" "godox_property.c" "speaker.c"
    EMBED_FILES "ch14_packed.bin"
    INCLUDE_DIRS "."
    REQUIRES driver esp_lcd nvs_flash esp_timer espsdrtx es8311 efuse
)
