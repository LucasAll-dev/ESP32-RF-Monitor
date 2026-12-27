/* Defensive adaptation of the original wifiMng initialization and STA connection. */
#include "wifiMng.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static volatile bool connected;
static void on_wifi(void *arg,esp_event_base_t base,int32_t id,void *data){
 if(id==WIFI_EVENT_STA_CONNECTED)connected=true;
 if(id==WIFI_EVENT_STA_DISCONNECTED)connected=false;
}
esp_err_t wifi_init(void){
 esp_err_t e=esp_netif_init();if(e!=ESP_OK)return e;
 e=esp_event_loop_create_default();if(e!=ESP_OK && e!=ESP_ERR_INVALID_STATE)return e;
 if(!esp_netif_create_default_wifi_ap() || !esp_netif_create_default_wifi_sta())return ESP_ERR_NO_MEM;
 wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();
 e=esp_wifi_init(&cfg);if(e!=ESP_OK)return e;
 e=esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,on_wifi,NULL);if(e!=ESP_OK)return e;
 e=esp_wifi_set_storage(WIFI_STORAGE_RAM);if(e!=ESP_OK)return e;
 e=esp_wifi_set_mode(WIFI_MODE_STA);if(e!=ESP_OK)return e;
 e=esp_wifi_start();if(e!=ESP_OK)return e;
 return esp_wifi_set_ps(WIFI_PS_NONE);
}
bool wifi_is_connected(void){return connected;}
esp_err_t wifi_connect(const char *ssid,const char *password){
 if(!ssid || !*ssid || strlen(ssid)>32 || (password && strlen(password)>64))return ESP_ERR_INVALID_ARG;
 wifi_config_t cfg={0};
 memcpy(cfg.sta.ssid,ssid,strlen(ssid));
 if(password)memcpy(cfg.sta.password,password,strlen(password));
 if(!password || !*password)cfg.sta.threshold.authmode=WIFI_AUTH_OPEN;
 cfg.sta.pmf_cfg.capable=true;
 esp_err_t e=esp_wifi_set_config(WIFI_IF_STA,&cfg);if(e!=ESP_OK)return e;
 for(unsigned attempt=0;attempt<3;attempt++){
  connected=false;e=esp_wifi_connect();if(e!=ESP_OK)continue;
  for(unsigned i=0;i<100;i++){
   if(connected)return ESP_OK;
   vTaskDelay(pdMS_TO_TICKS(100));
  }
  esp_wifi_disconnect();vTaskDelay(pdMS_TO_TICKS(1000));
 }
 return ESP_FAIL;
}
