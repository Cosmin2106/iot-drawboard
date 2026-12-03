file(GLOB_RECURSE SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/ui/*.cpp"
)

idf_component_register(
        SRCS ${SOURCES}
        INCLUDE_DIRS "include"
        REQUIRES esp_adc esp_driver_gpio esp_driver_i2c esp_wifi esp_event esp_netif nvs_flash esp_http_server u8g2 freertos mbedtls
)
