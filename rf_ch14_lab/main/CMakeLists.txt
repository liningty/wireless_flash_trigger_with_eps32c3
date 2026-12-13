idf_component_register(
    SRCS "main.c" "godox_property.c" "direct_panel.c"
         "../../main/board_io.c" "../../main/board_view.c" "../../main/speaker.c"
    EMBED_FILES "ch14_sequence_iq.bin"
    PRIV_INCLUDE_DIRS "../../main"
    PRIV_REQUIRES espsdrtx esp_timer driver esp_lcd es8311 efuse
)
