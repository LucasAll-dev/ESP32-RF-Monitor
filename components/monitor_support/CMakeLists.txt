idf_component_register(
 SRCS src/TaskManager.c src/bleMng.c src/ble_sniffer.c src/ble_identify.c
      src/npl_event_deinit_fix.c src/mdns_discovery.c src/ssdp_discovery.c src/wifi_monitor.c
 INCLUDE_DIRS include
 REQUIRES esp_coex bt esp_wifi esp_netif esp_event esp_timer json lwip espressif__mdns)
target_compile_definitions(${COMPONENT_LIB} PRIVATE DEFENSIVE_INTEGRATED=1)
