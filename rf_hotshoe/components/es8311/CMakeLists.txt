set(codec_drivers driver)
if(IDF_VERSION_MAJOR GREATER_EQUAL 6)
    list(APPEND codec_drivers esp_driver_gpio)
endif()

idf_component_register(
    SRCS "es8311.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "priv_include"
    REQUIRES ${codec_drivers}
)
