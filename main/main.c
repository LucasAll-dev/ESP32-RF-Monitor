#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "board.h"
#include "display.h"
#include "boot_animation.h"
#include "rf.h"
#include "ble_monitor.h"
#include "web.h"
#include "service.h"
#include "settings.h"
#include "ble_sniffer.h"
#include "freertos/queue.h"
#include "storage.h"
#include "esp_netif.h"
#include "cJSON.h"
#include "scanner.h"
#include "mdns.h"
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include <stdlib.h>
#include "TaskManager.h"
#include "wifiMng.h"

#include "esp_random.h"
#include "esp_mac.h"
#include "esp_attr.h"

static const char *tag="rf_monitor";
static adc_oneshot_unit_handle_t adc;
static bool oled_ok, wifi_ok, nvs_ok, rf_ok, ble_ok;
static unsigned rf_hits, rf_samples;
static char admin_token[25];
static bool web_ok, input_ok;
RTC_DATA_ATTR static uint32_t safe_boot_flag;
static bool safe_boot;
static uint8_t boot_bios=1;
static uint8_t interface_mode=2; /* 0 OLED, 1 web, 2 both */
/* Protected by lock together with scan.scanning. */
static bool scan_requested, connecting;
static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
static struct { unsigned count; bool scanning; wifi_ap_record_t records[16]; } scan;
static QueueHandle_t commands;
static bool rf_send_requested;
static unsigned rf_rx_count,rf_tx_count,rf_errors;
static int gateway_result;
static char rf_history[96]="No snapshot";
static char discovery_result[1024]="[]";
esp_err_t service_submit(const service_command_t *c){
 if(!c || (unsigned)c->action>CMD_RF_HISTORY || !commands)return ESP_ERR_INVALID_ARG;
 if((c->action==CMD_SCAN || c->action==CMD_CONNECT || c->action==CMD_MDNS ||
     c->action==CMD_SSDP || c->action==CMD_GATEWAY) && !wifi_ok)return ESP_ERR_INVALID_STATE;
 if((c->action==CMD_BLE_START || c->action==CMD_BLE_STOP) && safe_boot)return ESP_ERR_INVALID_STATE;
 if(c->action==CMD_RF_TEST && !rf_ok)return ESP_ERR_INVALID_STATE;
 if(c->action==CMD_CONNECT && (!c->ssid[0] || !memchr(c->ssid,0,sizeof(c->ssid)) ||
    !memchr(c->password,0,sizeof(c->password))))return ESP_ERR_INVALID_ARG;
 return xQueueSend(commands,c,0)==pdTRUE?ESP_OK:ESP_ERR_TIMEOUT;
}
static void log_event(const char *event){storage_event(event);}
/* TCP reachability of the configured gateway on port 80. A refused
   connection also proves the host replied. No subnet sweep is performed. */
static int test_gateway(void){
 esp_netif_t *sta=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
 esp_netif_ip_info_t ip={0};
 if(!sta || !wifi_is_connected() || esp_netif_get_ip_info(sta,&ip)!=ESP_OK || !ip.gw.addr)return -1;
 int fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(fd<0)return -2;
 struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(80),.sin_addr.s_addr=ip.gw.addr};
 if(fcntl(fd,F_SETFL,O_NONBLOCK)<0){close(fd);return -2;}
 int rc=connect(fd,(struct sockaddr *)&a,sizeof(a));
 if(rc==0){close(fd);return 1;}
 if(errno!=EINPROGRESS){int e=errno;close(fd);return e==ECONNREFUSED?1:-2;}
 fd_set w;FD_ZERO(&w);FD_SET(fd,&w);struct timeval timeout={.tv_sec=2};
 rc=select(fd+1,NULL,&w,NULL,&timeout);
 int err=0;socklen_t len=sizeof(err);
 if(rc>0 && getsockopt(fd,SOL_SOCKET,SO_ERROR,&err,&len)!=0)err=errno;
 close(fd);
 return rc==0?-3:rc<0?-2:(err==0 || err==ECONNREFUSED)?1:-2;
}
static void service_worker(void *arg){
 service_command_t c;
 bool tested=false;
 int64_t last_info=0;
 int64_t last_stats=esp_timer_get_time();
 while(1){
  if(!tested && storage_ready()){storage_self_test();tested=true;}
  storage_flush_due();
  int64_t info_now=esp_timer_get_time();
  if(info_now-last_info>=5000000 || !last_info){
   storage_info_refresh();last_info=info_now;
  }
  int64_t now=esp_timer_get_time();
  if(storage_ready() && now-last_stats>=300000000LL){
   portENTER_CRITICAL(&lock);
   unsigned networks=scan.count,hits=rf_hits,samples=rf_samples,rx=rf_rx_count,tx=rf_tx_count,errors=rf_errors;
   portEXIT_CRITICAL(&lock);
   ble_snapshot_t bs={0};monitor_ble_snapshot(&bs);
   char line[96];int n=snprintf(line,sizeof(line),"uptime_s=%lld networks=%u\n",now/1000000,networks);
   if(n>0 && n<sizeof(line))storage_write(STORAGE_WIFI,"summary",line,n);
   n=snprintf(line,sizeof(line),"uptime_s=%lld devices=%u\n",now/1000000,bs.count);
   if(n>0 && n<sizeof(line))storage_write(STORAGE_BLE,"summary",line,n);
   n=snprintf(line,sizeof(line),"uptime_s=%lld hits=%u samples=%u rx=%u tx=%u errors=%u\n",
              now/1000000,hits,samples,rx,tx,errors);
   if(n>0 && n<sizeof(line))storage_write(STORAGE_RF,"summary",line,n);
   last_stats=now;
  }
  if(xQueueReceive(commands,&c,pdMS_TO_TICKS(1000))!=pdTRUE)continue;
  switch(c.action){
   case CMD_SCAN:portENTER_CRITICAL(&lock);scan_requested=true;portEXIT_CRITICAL(&lock);break;
   case CMD_BLE_START:if(ble_sniffer_start()!=ESP_OK)log_event("BLE_START_FAILED");break;
   case CMD_BLE_STOP:ble_sniffer_stop();ble_sniffer_clear();break;
   case CMD_CONNECT:{
    portENTER_CRITICAL(&lock);connecting=true;portEXIT_CRITICAL(&lock);
    bool busy=true;
    for(unsigned i=0;i<100 && busy;i++){
     portENTER_CRITICAL(&lock);busy=scan.scanning;portEXIT_CRITICAL(&lock);
     if(busy)vTaskDelay(pdMS_TO_TICKS(100));
    }
    if(!busy)log_event(wifi_connect(c.ssid,c.password)==ESP_OK?"STA_CONNECTED":"STA_FAILED");
    else log_event("STA_BUSY");
    portENTER_CRITICAL(&lock);connecting=false;portEXIT_CRITICAL(&lock);break;
   }
   case CMD_MDNS:case CMD_SSDP:{
    char *result=c.action==CMD_MDNS?mdns_discover():ssdp_discover();
    portENTER_CRITICAL(&lock);
    if(result && strlen(result)<sizeof(discovery_result))strcpy(discovery_result,result);
    else strcpy(discovery_result,"[]");
    portEXIT_CRITICAL(&lock);free(result);break;
   }
   case CMD_STORAGE_RETRY:storage_probe();break;
   case CMD_RF_HISTORY:{
    char snapshot[sizeof(rf_history)]={0};size_t n=0;
    esp_err_t e=storage_read(STORAGE_RF,"summary",snapshot,sizeof(snapshot)-1,&n);
    portENTER_CRITICAL(&lock);
    if(e==ESP_OK){memcpy(rf_history,snapshot,n);rf_history[n]=0;}
    else strcpy(rf_history,"No snapshot");
    portEXIT_CRITICAL(&lock);break;
   }
   case CMD_GATEWAY:{
    int result=test_gateway();
    portENTER_CRITICAL(&lock);gateway_result=result;portEXIT_CRITICAL(&lock);
    log_event(result==1?"GATEWAY_REPLIED":"GATEWAY_TEST_FAILED");break;
   }
   case CMD_RF_TEST:portENTER_CRITICAL(&lock);rf_send_requested=true;portEXIT_CRITICAL(&lock);break;
   case CMD_MODE:case CMD_BOOT:{
    monitor_settings_t v=settings_snapshot();
    if(c.action==CMD_MODE && c.value<=2)v.mode=c.value;
    else if(c.action==CMD_BOOT && c.value<=1)v.boot_bios=c.value;
    else break;
    if(settings_save(v)==ESP_OK && c.action==CMD_MODE)esp_restart();
    break;
   }
  }
  memset(&c,0,sizeof(c));
 }
}
static void status_json(char *buf,unsigned size){
 portENTER_CRITICAL(&lock);
 unsigned networks=scan.count;
 portEXIT_CRITICAL(&lock);
 ble_snapshot_t bs={0};monitor_ble_snapshot(&bs);
 snprintf(buf,size,"{\"mode\":%u,\"networks\":%u,\"ble_devices\":%u,\"heap\":%lu}",
 interface_mode,networks,bs.count,(unsigned long)esp_get_free_heap_size());
}
static void wifi_event(void *arg,esp_event_base_t base,int32_t id,void *data){
 if(base==WIFI_EVENT && id==WIFI_EVENT_SCAN_DONE){
  wifi_event_sta_scan_done_t *d=data;
  uint16_t n=16; wifi_ap_record_t records[16];
  esp_err_t e=d->status?ESP_FAIL:esp_wifi_scan_get_ap_records(&n,records);
  if(e!=ESP_OK){
   n=0;
   ESP_LOGW(tag,"Wi-Fi scan result failed, status=%u error=%s", (unsigned)d->status, esp_err_to_name(e));
   esp_err_t clear=esp_wifi_clear_ap_list();
   if(clear!=ESP_OK) ESP_LOGW(tag,"Clear scan list failed: %s",esp_err_to_name(clear));
  }
  portENTER_CRITICAL(&lock);
  scan.count=n; memcpy(scan.records,records,n*sizeof(records[0])); scan.scanning=false;
  portEXIT_CRITICAL(&lock);
 }
}
static bool init_wifi(void){
 if(wifi_init()!=ESP_OK)return false;

 if(esp_event_handler_register(WIFI_EVENT,WIFI_EVENT_SCAN_DONE,wifi_event,NULL)!=ESP_OK)return false;
 if(interface_mode==0)return true;
 if(esp_wifi_set_storage(WIFI_STORAGE_RAM)!=ESP_OK || esp_wifi_set_mode(WIFI_MODE_APSTA)!=ESP_OK) return false;
 uint8_t random_bytes[12];esp_fill_random(random_bytes,sizeof(random_bytes));
 for(unsigned i=0;i<12;i++)snprintf(admin_token+i*2,3,"%02X",random_bytes[i]);
 uint8_t mac[6]; if(esp_read_mac(mac,ESP_MAC_WIFI_SOFTAP)!=ESP_OK)return false;
 wifi_config_t ap={0};
 snprintf((char *)ap.ap.ssid,sizeof(ap.ap.ssid),"RF-MON-%02X%02X",mac[4],mac[5]);
 ap.ap.ssid_len=strlen((char *)ap.ap.ssid);
 memcpy(ap.ap.password,admin_token,24);ap.ap.authmode=WIFI_AUTH_WPA2_PSK;
 ap.ap.max_connection=2;ap.ap.channel=1;
 if(esp_wifi_set_config(WIFI_IF_AP,&ap)!=ESP_OK)return false;
 return true;
}
static void monitor_task(void *arg){
 TickType_t last=xTaskGetTickCount(); unsigned ticks=0;
 while(1){
  if(ticks && ticks%30==0)ble_sniffer_clear();
  if(rf_ok){
   portENTER_CRITICAL(&lock);bool send=rf_send_requested;rf_send_requested=false;portEXIT_CRITICAL(&lock);
   if(send){
    esp_err_t e=monitor_nrf_send_test();
    portENTER_CRITICAL(&lock);if(e==ESP_OK)rf_tx_count++;else rf_errors++;portEXIT_CRITICAL(&lock);
   }
   bool received=false;
   esp_err_t rx=monitor_nrf_receive(&received);
   portENTER_CRITICAL(&lock);if(received)rf_rx_count++;if(rx!=ESP_OK)rf_errors++;portEXIT_CRITICAL(&lock);
   unsigned hits=0, samples=0;
   for(unsigned ch=0;ch<84;ch++){
    bool hit=false;
    if(monitor_nrf_sample(ch,&hit)==ESP_OK){hits+=hit;samples++;}
    vTaskDelay(1);
   }
   portENTER_CRITICAL(&lock);rf_hits=hits;rf_samples=samples;portEXIT_CRITICAL(&lock);
  }
  portENTER_CRITICAL(&lock);
  bool start=wifi_ok && !connecting && !scan.scanning && (ticks%5==0 || scan_requested);
  if(start){scan.scanning=true;scan_requested=false;}
  portEXIT_CRITICAL(&lock);
  if(start){
   /* ESP-IDF 5.4.5 requires the default passive dwell with Bluetooth enabled. */
   wifi_scan_config_t cfg={.scan_type=WIFI_SCAN_TYPE_PASSIVE,
                           .scan_time.passive=WIFI_PASSIVE_SCAN_DEFAULT_TIME};
   esp_err_t e=esp_wifi_scan_start(&cfg,false);
   if(e!=ESP_OK){
    portENTER_CRITICAL(&lock);scan.scanning=false;portEXIT_CRITICAL(&lock);
    ESP_LOGW(tag,"Wi-Fi passive scan start failed: %s",esp_err_to_name(e));
   }
  }
  ticks++; vTaskDelayUntil(&last,pdMS_TO_TICKS(1000));
 }
}
typedef struct { int stable,raw; unsigned count; } button_t;
static bool pressed(button_t *b,int pin){
 int v=gpio_get_level(pin);
 if(v!=b->raw){b->raw=v;b->count=0;}
 if(b->count<4)b->count++;
 if(b->count==4 && b->stable!=v){b->stable=v;return v==0;}
 return false;
}
typedef enum {
 ROOT, MONITORING, DIAGNOSTICS, SYSTEM_MENU, SETTINGS_MENU,
 WIFI_VIEW, BLE_VIEW, RF_VIEW, NETWORK_VIEW, SIGNAL_VIEW, SECURITY_VIEW,
 MEMORY_VIEW, CPU_VIEW, COMPONENT_VIEW, STORAGE_VIEW, MODE_VIEW, KEY_VIEW, NETWORK_DETAIL, DISPLAY_MENU, BOOT_VIEW, BLE_DETAIL, RF_CONFIRM, DISCOVERY_VIEW, TASK_VIEW, RECOVERY_VIEW, RF_HISTORY_VIEW,
 SCREEN_COUNT
} screen_t;
typedef struct { const char *label; screen_t target; } entry_t;
static const entry_t root_menu[]={{"MONITORING",MONITORING},{"DIAGNOSTICS",DIAGNOSTICS},{"SYSTEM",SYSTEM_MENU},{"SETTINGS",SETTINGS_MENU}};
static const entry_t monitoring_menu[]={{"WIFI MONITOR",WIFI_VIEW},{"BLE STATUS",BLE_VIEW},{"RF STATUS",RF_VIEW}};
static const entry_t diagnostics_menu[]={{"NETWORK INFO",NETWORK_VIEW},{"SIGNAL",SIGNAL_VIEW},{"SECURITY",SECURITY_VIEW},{"DISCOVERY",DISCOVERY_VIEW}};
static const entry_t system_menu[]={{"MEMORY",MEMORY_VIEW},{"PROCESSOR",CPU_VIEW},{"COMPONENTS",COMPONENT_VIEW},{"TASKS",TASK_VIEW},{"STORAGE",STORAGE_VIEW},{"RECOVERY",RECOVERY_VIEW}};
static const entry_t settings_menu[]={{"INTERFACE MODE",MODE_VIEW},{"WEB KEY",KEY_VIEW},{"DISPLAY",DISPLAY_MENU}};
static const entry_t display_menu[]={{"BOOT ANIMATION",BOOT_VIEW}};
static const entry_t *menu(screen_t s,unsigned *n){
 const entry_t *m=NULL; *n=0;
 switch(s){
 case ROOT:m=root_menu;*n=4;break;
 case MONITORING:m=monitoring_menu;*n=3;break;
 case DIAGNOSTICS:m=diagnostics_menu;*n=4;break;
 case SYSTEM_MENU:m=system_menu;*n=6;break;
 case SETTINGS_MENU:m=settings_menu;*n=3;break;
 case DISPLAY_MENU:m=display_menu;*n=1;break;
 default:break;
 }
 return m;
}
static const char *titles[SCREEN_COUNT]={
 "MAIN MENU","MONITORING","DIAGNOSTICS","SYSTEM","SETTINGS",
 "WIFI MONITOR","BLE STATUS","RF STATUS","NETWORK INFO","SIGNAL","SECURITY",
 "MEMORY","PROCESSOR","COMPONENTS","STORAGE","INTERFACE MODE","WEB KEY","NETWORK DETAIL","DISPLAY","BOOT ANIMATION","BLE DETAIL","RF TEST","DISCOVERY","TASKS","RECOVERY","RF HISTORY"
};
static void ui_task(void *arg){
 button_t sel={1,1,0},back={1,1,0},act={1,1,0};
 screen_t screen=ROOT,stack[8]; unsigned depth=0,selection[SCREEN_COUNT]={0};
 unsigned network_index=0,ble_index=0,frame=0; int filtered=0, pot_mark=0; bool initialized=false;
 bool show_key=false; uint8_t pending_mode=interface_mode;
 boot_components_t components={.oled=oled_ok,.input=input_ok,.adc=adc!=NULL,.nvs=nvs_ok,
  .wifi=wifi_ok,.ble=ble_ok,.rf=rf_ok,.web=web_ok,.web_enabled=interface_mode!=0};
 boot_animation_start(&components,settings_snapshot().boot_bios && oled_ok && interface_mode!=1);
 int64_t last_boot_frame=0;
 while(1){
  bool s=pressed(&sel,PIN_SELECT), b=pressed(&back,PIN_BACK), a=pressed(&act,PIN_ACTION);
  if(boot_animation_active(s)){
   int64_t now=esp_timer_get_time();
   if(now-last_boot_frame>=55000 && display_begin_frame()){
    boot_animation_draw();
    if(display_end_frame()!=ESP_OK)ESP_LOGW(tag,"Boot OLED transfer failed");
    last_boot_frame=now;
   }
   vTaskDelay(pdMS_TO_TICKS(20));continue;
  }
  int raw; bool moved=false;
  if(adc && adc_oneshot_read(adc,ADC_CHANNEL_6,&raw)==ESP_OK){
   if(!initialized){filtered=raw;pot_mark=raw;initialized=true;}
   filtered=(filtered*7+raw)/8;
   moved=abs(filtered-pot_mark)>24;
   if(moved)pot_mark=filtered;
  }
  unsigned count=0; const entry_t *entries=menu(screen,&count);
  if(entries && count && initialized){
   unsigned pos=(unsigned)filtered*count/4096;
   if(pos<count){
    unsigned old=selection[screen];
    /* A small dead band around each boundary prevents flicker. */
    int low=(int)(old*4096/count)-70, high=(int)((old+1)*4096/count)+70;
    if(filtered<low || filtered>=high || frame==0)selection[screen]=pos;
   }
  }
  if(screen==WIFI_VIEW && initialized){
   portENTER_CRITICAL(&lock);unsigned n=scan.count;portEXIT_CRITICAL(&lock);
   if(n)network_index=(unsigned)filtered*n/4096;
  }
  if(screen==BLE_VIEW && initialized){
   ble_sniffer_stats_t bs={0};ble_sniffer_get_stats(&bs);
   if(bs.unique_devices)ble_index=(unsigned)filtered*bs.unique_devices/4096;
  }
  if(screen==MODE_VIEW && initialized && moved)pending_mode=(unsigned)filtered*3/4096;
  if(b && depth){screen=stack[--depth];show_key=false;}
  else if(s && entries && depth<8){
   stack[depth++]=screen;screen=entries[selection[screen]].target;
   if(screen==MODE_VIEW)pending_mode=interface_mode;
   if(screen==KEY_VIEW)show_key=false;
  }else if(s && screen==WIFI_VIEW && depth<8){
   stack[depth++]=screen;screen=NETWORK_DETAIL;
  }else if(s && screen==BLE_VIEW && depth<8){
   stack[depth++]=screen;screen=BLE_DETAIL;
  }else if(s && screen==RECOVERY_VIEW){
   safe_boot_flag=0x53414645;esp_restart();
  }else if(s && screen==DISCOVERY_VIEW){
   service_command_t cmd={.action=CMD_SSDP};service_submit(&cmd);
  }else if(s && screen==RF_VIEW && depth<8){
   stack[depth++]=screen;screen=RF_CONFIRM;
  }else if(s && screen==RF_CONFIRM){
   service_command_t cmd={.action=CMD_RF_TEST};service_submit(&cmd);
   screen=stack[--depth];
  }else if(s && screen==BOOT_VIEW){
   monitor_settings_t v=settings_snapshot();v.boot_bios=!v.boot_bios;
   if(settings_save(v)==ESP_OK)boot_bios=v.boot_bios;
  }else if(s && screen==MODE_VIEW){
   monitor_settings_t v=settings_snapshot();v.mode=pending_mode;
   if(settings_save(v)==ESP_OK)esp_restart();
   else ESP_LOGW(tag,"Mode save failed");
  }
  if(a && screen==RF_VIEW && depth<8){
   service_command_t cmd={.action=CMD_RF_HISTORY};
   if(service_submit(&cmd)==ESP_OK){stack[depth++]=screen;screen=RF_HISTORY_VIEW;}
  }
  if(a && screen==NETWORK_VIEW){
   service_command_t cmd={.action=CMD_GATEWAY};service_submit(&cmd);
  }
  if(a && screen==DISCOVERY_VIEW){
   service_command_t cmd={.action=CMD_MDNS};service_submit(&cmd);
  }


  if(a && (screen==BLE_VIEW || screen==WIFI_VIEW)){
   service_command_t cmd={.action=screen==WIFI_VIEW?CMD_SCAN:
                         ble_sniffer_is_running()?CMD_BLE_STOP:CMD_BLE_START};
   service_submit(&cmd);
  }

  if(a && screen==KEY_VIEW)show_key=!show_key;
  if(oled_ok && interface_mode!=1 && frame%5==0 && display_begin_frame()){
   char line[32];
   display_text(5,3,"RF MONITOR // SYS",false);
   display_rect(0,15,128,1,true,true);
   if(entries){
    unsigned first=selection[screen]>=4?selection[screen]-3:0;
    for(unsigned row=0;row<4 && first+row<count;row++){
     unsigned i=first+row;int y=18+(int)row*10; bool active=selection[screen]==i;
     if(active)display_rect(2,y,124,9,true,true);
     display_text(6,y+1,entries[i].label,active);
    }
   }else{
    display_text(5,18,titles[screen],false);
    if(screen==WIFI_VIEW || screen==NETWORK_DETAIL || screen==SIGNAL_VIEW || screen==SECURITY_VIEW){
     portENTER_CRITICAL(&lock);
     unsigned n=scan.count; bool busy=scan.scanning; wifi_ap_record_t ap={0};
     if(network_index<n)ap=scan.records[network_index];
     portEXIT_CRITICAL(&lock);
     if(screen==WIFI_VIEW){
      snprintf(line,sizeof(line),"NETWORKS %u %s",n,busy?"BUSY":"");display_text(5,28,line,false);
      if(n){snprintf(line,sizeof(line),"%.20s",ap.ssid);display_text(5,38,line,true);}
     }else if(n){
      if(screen==SECURITY_VIEW){snprintf(line,sizeof(line),"AUTH MODE %d",ap.authmode);display_text(5,30,line,false);}
      else{
       snprintf(line,sizeof(line),"%.20s",ap.ssid);display_text(5,28,line,false);
       snprintf(line,sizeof(line),"RSSI %d CH %d",ap.rssi,ap.primary);display_text(5,38,line,false);
       snprintf(line,sizeof(line),"AUTH %d",ap.authmode);display_text(5,48,line,false);
      }
     }else display_text(5,30,"NO NETWORK",false);
    }else if(screen==NETWORK_VIEW){
     esp_netif_t *sta=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
     esp_netif_ip_info_t ip={0};
     if(sta && esp_netif_get_ip_info(sta,&ip)==ESP_OK){
      snprintf(line,sizeof(line),"IP " IPSTR,IP2STR(&ip.ip));display_text(5,28,line,false);
      snprintf(line,sizeof(line),"GW " IPSTR,IP2STR(&ip.gw));display_text(5,38,line,false);
      snprintf(line,sizeof(line),"MASK " IPSTR,IP2STR(&ip.netmask));display_text(5,48,line,false);
     }
    }else if(screen==BLE_VIEW || screen==BLE_DETAIL){
     ble_sniffer_stats_t bs={0};ble_sniffer_get_stats(&bs);
     snprintf(line,sizeof(line),"DEV %u %s",bs.unique_devices,ble_sniffer_is_running()?"ON":"OFF");display_text(5,28,line,false);
     ble_sniffer_device_t dev={0};
     /* Copy a bounded table outside the display lock. */
     if(bs.unique_devices){
      ble_sniffer_device_t *list=calloc(bs.unique_devices,sizeof(*list));
      if(list){size_t n=ble_sniffer_get_devices(list,bs.unique_devices);
       if(n){unsigned i=ble_index<n?ble_index:0;dev=list[i];}
       free(list);
      }
      snprintf(line,sizeof(line),"RSSI %d",dev.last_rssi);display_text(5,38,line,false);
      dev.name[sizeof(dev.name)-1]=0;display_text(5,48,dev.name,false);
     }
    }else if(screen==RF_CONFIRM){
     display_text(5,28,"SEND TEST PACKET?",false);
     display_text(5,40,"SELECT TO CONFIRM",false);
    }else if(screen==DISCOVERY_VIEW){
     display_text(5,28,"ACTION: MDNS",false);
     display_text(5,38,"SELECT: SSDP",false);
     display_text(5,48,"RESULTS IN WEB",false);
    }else if(screen==RECOVERY_VIEW){
     display_text(5,28,"SELECT: SAFE BOOT",false);
     display_text(5,38,"RADIOS OFF",false);
    }else if(screen==TASK_VIEW){
     snprintf(line,sizeof(line),"TASKS %d",task_manager_get_task_count());display_text(5,28,line,false);
     snprintf(line,sizeof(line),"UI STACK %lu",(unsigned long)task_manager_get_free_stack_bytes("ui"));display_text(5,38,line,false);
    }else if(screen==RF_VIEW){
     portENTER_CRITICAL(&lock);unsigned hits=rf_hits,samples=rf_samples;portEXIT_CRITICAL(&lock);
     display_text(5,28,rf_ok?"SPI READY":"UNAVAILABLE",false);
     snprintf(line,sizeof(line),"ACTIVITY %u/%u",hits,samples);display_text(5,38,line,false);
     portENTER_CRITICAL(&lock);unsigned rx=rf_rx_count,tx=rf_tx_count,err=rf_errors;portEXIT_CRITICAL(&lock);
     snprintf(line,sizeof(line),"RX %u TX %u E %u",rx,tx,err);display_text(5,48,line,false);
    }else if(screen==RF_HISTORY_VIEW){
     char snapshot[sizeof(rf_history)];
     portENTER_CRITICAL(&lock);memcpy(snapshot,rf_history,sizeof(snapshot));portEXIT_CRITICAL(&lock);
     long long up=0;unsigned hits=0,samples=0,rx=0,tx=0,errors=0;
     if(sscanf(snapshot,"uptime_s=%lld hits=%u samples=%u rx=%u tx=%u errors=%u",
               &up,&hits,&samples,&rx,&tx,&errors)==6){
      snprintf(line,sizeof(line),"UP %lld S",up);display_text(5,28,line,false);
      snprintf(line,sizeof(line),"ACT %u/%u",hits,samples);display_text(5,38,line,false);
      snprintf(line,sizeof(line),"RX %u TX %u E %u",rx,tx,errors);display_text(5,48,line,false);
     }else display_text(5,32,"NO SNAPSHOT",false);
    }else if(screen==STORAGE_VIEW){
     storage_info_t info;
     if(storage_cached_info(&info)==ESP_OK){
      snprintf(line,sizeof(line),"TOTAL %lu KB",(unsigned long)(info.total/1024));display_text(5,28,line,false);
      snprintf(line,sizeof(line),"USED %lu FREE %lu",(unsigned long)(info.used/1024),(unsigned long)(info.available/1024));display_text(5,38,line,false);
      snprintf(line,sizeof(line),"TEST %s",storage_test_state());display_text(5,48,line,false);
     }else display_text(5,32,storage_state(),false);
    }else if(screen==MEMORY_VIEW){
     snprintf(line,sizeof(line),"HEAP %lu",(unsigned long)esp_get_free_heap_size());display_text(5,30,line,false);
     snprintf(line,sizeof(line),"MIN %lu",(unsigned long)esp_get_minimum_free_heap_size());display_text(5,40,line,false);
    }else if(screen==CPU_VIEW){
     snprintf(line,sizeof(line),"UP %lld S",esp_timer_get_time()/1000000);display_text(5,30,line,false);
     snprintf(line,sizeof(line),"CORES %d",portNUM_PROCESSORS);display_text(5,40,line,false);
    }else if(screen==COMPONENT_VIEW){
     snprintf(line,sizeof(line),"WIFI %d BLE %d",wifi_ok,ble_ok);display_text(5,30,line,false);
     snprintf(line,sizeof(line),"RF %d NVS %d",rf_ok,nvs_ok);display_text(5,40,line,false);
    }else if(screen==MODE_VIEW){
     display_text(5,32,pending_mode==0?"OLED ONLY":pending_mode==1?"WEB ONLY":"OLED + WEB",true);
     display_text(5,44,"SELECT TO SAVE",false);
    }else if(screen==BOOT_VIEW){
     display_text(5,32,settings_snapshot().boot_bios?"BIOS":"OFF",true);
     display_text(5,44,"SELECT TO TOGGLE",false);
    }else if(screen==KEY_VIEW){
     if(show_key){char part[13];memcpy(part,admin_token,12);part[12]=0;
      display_text(5,30,part,false);display_text(5,40,admin_token+12,false);}
     else display_text(5,32,"ACTION: SHOW KEY",false);
    }
   }
   display_rect(0,56,128,1,true,true);
   display_text(5,57,screen==ROOT?"SELECT: OPEN":"BACK / SELECT / ACT",false);
   if(display_end_frame()!=ESP_OK){ESP_LOGW(tag,"OLED frame transfer failed");oled_ok=false;}
  }
  frame++; if(frame>=100000)frame=1;
  vTaskDelay(pdMS_TO_TICKS(20));
 }
}
void app_main(void){
 if(task_manager_init()!=ESP_OK){ESP_LOGE(tag,"Task manager unavailable");return;}
 esp_err_t n=nvs_flash_init(); nvs_ok=n==ESP_OK;
 settings_load();
 monitor_settings_t initial=settings_snapshot();
 interface_mode=initial.mode;boot_bios=initial.boot_bios;
 oled_ok=display_init()==ESP_OK;
 if(oled_ok && display_begin_frame()){
  display_text(5,3,"RF MONITOR BOOT",false);
  display_rect(0,15,128,1,true,true);
  display_text(5,20,nvs_ok?"NVS OK":"NVS FAIL",false);
  if(display_end_frame()!=ESP_OK)oled_ok=false;
 }
 gpio_config_t buttons={.pin_bit_mask=(1ULL<<PIN_SELECT)|(1ULL<<PIN_BACK)|(1ULL<<PIN_ACTION),
 .mode=GPIO_MODE_INPUT,.pull_up_en=GPIO_PULLUP_ENABLE,.pull_down_en=GPIO_PULLDOWN_DISABLE,.intr_type=GPIO_INTR_DISABLE};
 input_ok=gpio_config(&buttons)==ESP_OK;
 if(gpio_get_level(PIN_SELECT)==0 && gpio_get_level(PIN_BACK)==0){
  interface_mode=2;
  monitor_settings_t v=settings_snapshot();v.mode=2;
  if(nvs_ok)settings_save(v);
 }
 safe_boot=safe_boot_flag==0x53414645 ||
  (gpio_get_level(PIN_SELECT)==0 && gpio_get_level(PIN_BACK)==0 && gpio_get_level(PIN_ACTION)==0);
 safe_boot_flag=0;
 if(safe_boot)interface_mode=2;
 adc_oneshot_unit_init_cfg_t au={.unit_id=ADC_UNIT_1};
 if(adc_oneshot_new_unit(&au,&adc)==ESP_OK){
  adc_oneshot_chan_cfg_t ac={.atten=ADC_ATTEN_DB_12,.bitwidth=ADC_BITWIDTH_DEFAULT};
  if(adc_oneshot_config_channel(adc,ADC_CHANNEL_6,&ac)!=ESP_OK)adc=NULL;
 }
 rf_ok=!safe_boot && monitor_nrf_init()==ESP_OK;
 wifi_ok=!safe_boot && nvs_ok && init_wifi();
 ble_ok=!safe_boot && nvs_ok && monitor_ble_init()==ESP_OK;
 if(interface_mode!=0 && wifi_ok){
  esp_err_t web_error=monitor_web_start(admin_token,status_json);
  web_ok=web_error==ESP_OK;
  if(web_ok)ESP_LOGI(tag,"Administrative HTTP server started on port 80");
  else ESP_LOGE(tag,"Administrative HTTP server failed: %s",esp_err_to_name(web_error));
 }else ESP_LOGI(tag,"Administrative HTTP server disabled");
 ESP_LOGI(tag,"OLED %d NVS %d ADC %d WiFi %d",oled_ok,nvs_ok,adc!=NULL,wifi_ok);
 storage_probe();
 log_event("BOOT");
 if(wifi_ok && mdns_init()==ESP_OK)mdns_hostname_set("esp32-rf-monitor");
 commands=xQueueCreate(8,sizeof(service_command_t));
 if(commands && task_manager_create_task(service_worker,"services",6144,NULL,4,NULL)!=ESP_OK){
  vQueueDelete(commands);commands=NULL;
 }
 if(task_manager_create_task(monitor_task,"monitor",4096,NULL,4,NULL)!=ESP_OK) ESP_LOGE(tag,"monitor task failed");
 if(task_manager_create_task(ui_task,"ui",4096,NULL,5,NULL)!=ESP_OK) ESP_LOGE(tag,"ui task failed");
}

char *service_details(void){
 cJSON *root=cJSON_CreateObject();if(!root)return NULL;
 cJSON_AddNumberToObject(root,"mode",interface_mode);
 cJSON_AddNumberToObject(root,"heap",esp_get_free_heap_size());
 cJSON_AddNumberToObject(root,"min_heap",esp_get_minimum_free_heap_size());
 cJSON_AddNumberToObject(root,"uptime_s",esp_timer_get_time()/1000000);
 cJSON_AddBoolToObject(root,"sta_connected",wifi_is_connected());
 cJSON_AddBoolToObject(root,"ble_running",ble_sniffer_is_running());
 cJSON_AddBoolToObject(root,"storage",storage_ready());
 cJSON_AddStringToObject(root,"storage_state",storage_state());
 esp_netif_t *sta=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
 esp_netif_ip_info_t ip={0};esp_netif_dns_info_t dns={0};char addr[16];
 if(sta && esp_netif_get_ip_info(sta,&ip)==ESP_OK){
  snprintf(addr,sizeof(addr),IPSTR,IP2STR(&ip.ip));cJSON_AddStringToObject(root,"ip",addr);
  snprintf(addr,sizeof(addr),IPSTR,IP2STR(&ip.gw));cJSON_AddStringToObject(root,"gateway",addr);
  snprintf(addr,sizeof(addr),IPSTR,IP2STR(&ip.netmask));cJSON_AddStringToObject(root,"mask",addr);
  if(esp_netif_get_dns_info(sta,ESP_NETIF_DNS_MAIN,&dns)==ESP_OK && dns.ip.type==ESP_IPADDR_TYPE_V4){
   snprintf(addr,sizeof(addr),IPSTR,IP2STR(&dns.ip.u_addr.ip4));cJSON_AddStringToObject(root,"dns",addr);
  }
 }
 wifi_ap_record_t records[16];unsigned count;char discovery[sizeof(discovery_result)];
 portENTER_CRITICAL(&lock);
 count=scan.count;memcpy(records,scan.records,count*sizeof(records[0]));
 memcpy(discovery,discovery_result,sizeof(discovery));
 portEXIT_CRITICAL(&lock);

 portENTER_CRITICAL(&lock);int gw=gateway_result;portEXIT_CRITICAL(&lock);
 cJSON_AddNumberToObject(root,"gateway_tcp80_result",gw);
 cJSON *net=cJSON_AddArrayToObject(root,"networks");
 for(unsigned i=0;i<count;i++){
  cJSON *o=cJSON_CreateObject();if(!o)break;cJSON_AddItemToArray(net,o);
  char ssid[33];memcpy(ssid,records[i].ssid,32);ssid[32]=0;
  cJSON_AddStringToObject(o,"ssid",ssid);cJSON_AddNumberToObject(o,"rssi",records[i].rssi);
  cJSON_AddNumberToObject(o,"channel",records[i].primary);cJSON_AddNumberToObject(o,"auth",records[i].authmode);
 }
 ble_sniffer_device_t *devices=calloc(8,sizeof(*devices));
 cJSON *ble=cJSON_AddArrayToObject(root,"ble");
 if(devices){
  size_t n=ble_sniffer_get_devices(devices,8);
  for(size_t i=0;i<n;i++){
   cJSON *o=cJSON_CreateObject();if(!o)break;cJSON_AddItemToArray(ble,o);
   devices[i].name[sizeof(devices[i].name)-1]=0;
   cJSON_AddStringToObject(o,"name",devices[i].name);cJSON_AddNumberToObject(o,"rssi",devices[i].last_rssi);
  }
  free(devices);
 }
 cJSON *found=cJSON_Parse(discovery);if(found)cJSON_AddItemToObject(root,"discovery",found);
 char *json=cJSON_PrintUnformatted(root);cJSON_Delete(root);return json;
}
