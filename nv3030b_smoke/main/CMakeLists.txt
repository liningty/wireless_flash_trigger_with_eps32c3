idf_component_register(SRCS "display_test.c"
    PRIV_REQUIRES esp_driver_gpio esp_driver_spi esp_driver_i2c esp_lcd)

if(NV3030B_REFERENCE_LOOP)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE NV3030B_REFERENCE_LOOP)
endif()
