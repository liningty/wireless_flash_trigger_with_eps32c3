idf_component_register(
    SRCS "main.c" "radio.c" "inputs.c"
         "../../rf_hotshoe/main/ui_view.c" "../../rf_hotshoe/main/settings.c"
    INCLUDE_DIRS "." "../../rf_hotshoe/main"
    EMBED_FILES "boot_splash.rgb565"
    PRIV_REQUIRES tk018f3716 esp_driver_gpio esp_driver_uart esp_driver_pcnt
                  esp_timer esp_adc nvs_flash
)

if(S3_UART_FIXTURE)
    target_sources(${COMPONENT_LIB} PRIVATE "../tests/uart_fixture.c")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE S3_UART_FIXTURE=1)
endif()
