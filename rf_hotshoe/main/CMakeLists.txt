set(rf_board_drivers driver)
if(IDF_VERSION_MAJOR GREATER_EQUAL 6)
    list(APPEND rf_board_drivers esp_driver_gpio esp_driver_i2s esp_driver_ledc esp_driver_spi)
endif()

idf_component_register(
    SRCS "main.c" "settings.c" "rf_link.c" "hotshoe.c" "console.c"
         "board_ui.c" "ui_view.c" "godox_property.c" "speaker.c"
    EMBED_FILES "ch14_packed.bin"
    INCLUDE_DIRS "."
    REQUIRES ${rf_board_drivers} esp_lcd nvs_flash esp_timer espsdrtx es8311 efuse
)
