#include "ble_monitor.h"
#include "bleMng.h"
#include "ble_sniffer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
/* Adapter to the original NimBLE host and passive scanner. */
esp_err_t monitor_ble_init(void){
 esp_err_t e=ble_init();if(e!=ESP_OK)return e;
 for(unsigned i=0;i<100 && !ble_is_ready();i++)vTaskDelay(pdMS_TO_TICKS(20));
 if(!ble_is_ready())return ESP_ERR_TIMEOUT;
 return ble_sniffer_start();
}
void monitor_ble_snapshot(ble_snapshot_t *out){
 if(!out)return;
 memset(out,0,sizeof(*out));
 ble_sniffer_stats_t stats={0};ble_sniffer_get_stats(&stats);
 out->count=stats.unique_devices;
 ble_sniffer_device_t d={0};
 if(ble_sniffer_get_devices(&d,1)){
  out->rssi=d.last_rssi;
  memcpy(out->name,d.name,sizeof(out->name)-1);
 }
}
