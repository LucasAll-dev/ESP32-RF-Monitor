#include "network_access.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_random.h"
#include "esp_mac.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include <stdio.h>
#include <string.h>

#ifdef RF_MONITOR_LOCAL_DEV
#include "dev_credentials.local.h"
_Static_assert(sizeof(RF_DEV_SSID)>1 && sizeof(RF_DEV_SSID)<=33,"SSID length");
_Static_assert(sizeof(RF_DEV_WIFI_PASSWORD)>=9 && sizeof(RF_DEV_WIFI_PASSWORD)<=64,"WPA2 password length");
_Static_assert(sizeof(RF_DEV_ADMIN_PASSWORD)>1 && sizeof(RF_DEV_ADMIN_PASSWORD)<=25,"OLED token length");
#endif

static const char *tag="access_point";
static portMUX_TYPE guard=portMUX_INITIALIZER_UNLOCKED;
static access_point_info_t info;
static esp_netif_t *ap_netif;

void access_point_snapshot(access_point_info_t *out){
 if(!out)return;
 portENTER_CRITICAL(&guard);*out=info;portEXIT_CRITICAL(&guard);
}

static void ap_event(void *arg,esp_event_base_t base,int32_t id,void *data){
 if(id==WIFI_EVENT_AP_STOP){
  portENTER_CRITICAL(&guard);info.active=false;info.dhcp=false;portEXIT_CRITICAL(&guard);
  ESP_LOGI(tag,"AP stopped");return;
 }
 if(id!=WIFI_EVENT_AP_START)return;
 /* The default Wi-Fi handler brings the AP netif up before this callback. */
 esp_err_t start=esp_netif_dhcps_start(ap_netif);
 if(start!=ESP_OK && start!=ESP_ERR_ESP_NETIF_DHCP_ALREADY_STARTED)
  ESP_LOGE(tag,"DHCP start failed: %s",esp_err_to_name(start));
 esp_netif_ip_info_t ip={0};
 esp_netif_dhcp_status_t dhcp=ESP_NETIF_DHCP_INIT;
 esp_err_t ie=esp_netif_get_ip_info(ap_netif,&ip);
 esp_err_t de=esp_netif_dhcps_get_status(ap_netif,&dhcp);
 char addr[16]="unavailable";
 if(ie==ESP_OK)snprintf(addr,sizeof(addr),IPSTR,IP2STR(&ip.ip));
 portENTER_CRITICAL(&guard);
 info.active=true;info.dhcp=de==ESP_OK && dhcp==ESP_NETIF_DHCP_STARTED;
 snprintf(info.ip,sizeof(info.ip),"%s",addr);
 access_point_info_t copy=info;
 portEXIT_CRITICAL(&guard);
 ESP_LOGI(tag,"AP started SSID=%s IP=%s DHCP=%s WPA2-PSK",
          copy.ssid,copy.ip,copy.dhcp?"started":"not started");
}

esp_err_t access_point_start(char *token,size_t capacity){
 if(!token || capacity<25)return ESP_ERR_INVALID_ARG;
 wifi_config_t cfg={0};
 const char *wifi_password;
#ifdef RF_MONITOR_LOCAL_DEV
 if(capacity<sizeof(RF_DEV_ADMIN_PASSWORD))return ESP_ERR_INVALID_SIZE;
 memcpy(cfg.ap.ssid,RF_DEV_SSID,sizeof(RF_DEV_SSID)-1);
 cfg.ap.ssid_len=sizeof(RF_DEV_SSID)-1;
 strcpy(token,RF_DEV_ADMIN_PASSWORD);
 wifi_password=RF_DEV_WIFI_PASSWORD;
 ESP_LOGW(tag,"Local development credentials enabled");
#else
 uint8_t random_bytes[12],mac[6];
 esp_fill_random(random_bytes,sizeof(random_bytes));
 for(unsigned i=0;i<sizeof(random_bytes);i++)snprintf(token+i*2,3,"%02X",random_bytes[i]);
 memset(random_bytes,0,sizeof(random_bytes));
 esp_err_t me=esp_read_mac(mac,ESP_MAC_WIFI_SOFTAP);if(me!=ESP_OK)return me;
 cfg.ap.ssid_len=snprintf((char *)cfg.ap.ssid,sizeof(cfg.ap.ssid),"RF-MON-%02X%02X",mac[4],mac[5]);
 wifi_password=token;
#endif
 memcpy(cfg.ap.password,wifi_password,strlen(wifi_password));
 cfg.ap.authmode=WIFI_AUTH_WPA2_PSK;
 cfg.ap.max_connection=2;
 cfg.ap.channel=1;
 ap_netif=esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
 if(!ap_netif)return ESP_ERR_NOT_FOUND;
 esp_netif_dhcp_status_t status;
 esp_err_t e=esp_netif_dhcps_get_status(ap_netif,&status);if(e!=ESP_OK)return e;
 if(status!=ESP_NETIF_DHCP_STOPPED){
  e=esp_netif_dhcps_stop(ap_netif);if(e!=ESP_OK && e!=ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED)return e;
 }
 esp_netif_ip_info_t ip={0};
 ip.ip.addr=ESP_IP4TOADDR(192,168,4,1);
 ip.gw.addr=ip.ip.addr;
 ip.netmask.addr=ESP_IP4TOADDR(255,255,255,0);
 e=esp_netif_set_ip_info(ap_netif,&ip);if(e!=ESP_OK)return e;
 portENTER_CRITICAL(&guard);
 snprintf(info.ssid,sizeof(info.ssid),"%.*s",(int)cfg.ap.ssid_len,(char *)cfg.ap.ssid);
 snprintf(info.ip,sizeof(info.ip),"192.168.4.1");
 portEXIT_CRITICAL(&guard);
 e=esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,ap_event,NULL);if(e!=ESP_OK)return e;
 /* Configure the AP while Wi-Fi is stopped so it never starts with
    default credentials during the STA-to-APSTA transition. */
 e=esp_wifi_stop();if(e!=ESP_OK)return e;
 e=esp_wifi_set_mode(WIFI_MODE_APSTA);if(e!=ESP_OK)return e;
 e=esp_wifi_set_config(WIFI_IF_AP,&cfg);if(e!=ESP_OK)return e;
 memset(&cfg,0,sizeof(cfg));
 e=esp_wifi_start();if(e!=ESP_OK)return e;
 return ESP_OK;
}
