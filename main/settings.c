#include "settings.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
static monitor_settings_t current={2,1};
static StaticSemaphore_t buffer;
static SemaphoreHandle_t mutex;
void settings_load(void){
 if(!mutex)mutex=xSemaphoreCreateMutexStatic(&buffer);
 nvs_handle_t h;
 if(nvs_open("monitor_ui",NVS_READONLY,&h)!=ESP_OK)return;
 uint8_t v;
 if(nvs_get_u8(h,"mode",&v)==ESP_OK && v<=2)current.mode=v;
 if(nvs_get_u8(h,"boot_bios",&v)==ESP_OK && v<=1)current.boot_bios=v;
 nvs_close(h);
}
monitor_settings_t settings_snapshot(void){
 monitor_settings_t copy={2,1};
 if(mutex && xSemaphoreTake(mutex,portMAX_DELAY)==pdTRUE){
  copy=current;xSemaphoreGive(mutex);
 }
 return copy;
}
esp_err_t settings_save(monitor_settings_t v){
 if(!mutex || v.mode>2 || v.boot_bios>1)return ESP_ERR_INVALID_ARG;
 xSemaphoreTake(mutex,portMAX_DELAY);
 nvs_handle_t h;esp_err_t e=nvs_open("monitor_ui",NVS_READWRITE,&h);
 if(e==ESP_OK){
  e=nvs_set_u8(h,"mode",v.mode);
  if(e==ESP_OK)e=nvs_set_u8(h,"boot_bios",v.boot_bios);
  if(e==ESP_OK)e=nvs_commit(h);
  nvs_close(h);if(e==ESP_OK)current=v;
 }
 xSemaphoreGive(mutex);return e;
}
