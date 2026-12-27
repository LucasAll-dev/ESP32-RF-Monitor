idf_component_register(
 SRCS storage.c settings.c main.c display.c boot_animation.c rf.c web.c ble_monitor.c
 INCLUDE_DIRS "."
 REQUIRES monitor_support json lwip spiffs esp_coex esp_app_format spi_flash esp_hw_support bt esp_rom esp_timer driver esp_adc esp_wifi esp_netif nvs_flash esp_http_server)
target_compile_definitions(${COMPONENT_LIB} PRIVATE DEFENSIVE_INTEGRATED=1)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=npl_freertos_event_deinit")
