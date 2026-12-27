#include "boot_animation.h"
#include "display.h"
#include "esp_timer.h"
#include "esp_app_desc.h"
#include "esp_flash.h"
#include "esp_private/esp_clk.h"
#include "freertos/FreeRTOS.h"
#include <stdio.h>
#include <string.h>

typedef enum { IDENTIFY, PROCESSOR, MEMORY, COMPONENTS, FINISH, DONE } phase_t;
static phase_t phase=DONE;
static boot_components_t state;
static int64_t start_us, elapsed_ms;
static uint32_t flash_bytes;
static bool flash_valid, warning;
static unsigned cpu_mhz, cores;

void boot_animation_start(const boot_components_t *components,bool enabled){
 if(!components || !enabled){phase=DONE;return;}
 state=*components;
 warning=!state.oled || !state.input || !state.adc || !state.nvs ||
         !state.wifi || !state.ble || !state.rf || (state.web_enabled && !state.web);
 flash_valid=esp_flash_get_size(NULL,&flash_bytes)==ESP_OK;
 if(!flash_valid)warning=true;
 cpu_mhz=esp_clk_cpu_freq()/1000000;
 cores=portNUM_PROCESSORS;
 start_us=esp_timer_get_time();elapsed_ms=0;phase=IDENTIFY;
}
bool boot_animation_active(bool select_pressed){
 if(phase==DONE)return false;
 elapsed_ms=(esp_timer_get_time()-start_us)/1000;
 if(elapsed_ms>=5000 || (select_pressed && elapsed_ms>=4000)){phase=DONE;return false;}
 phase=elapsed_ms<800?IDENTIFY:elapsed_ms<1500?PROCESSOR:
       elapsed_ms<2500?MEMORY:elapsed_ms<4000?COMPONENTS:FINISH;
 return true;
}
static const char *status(bool ok){return ok?"OK":"FAIL";}
static void progress(unsigned pct){
 if(pct>100)pct=100;
 display_rect(5,45,118,11,false,true);
 unsigned filled=pct*20/100;
 for(unsigned i=0;i<filled;i++)display_rect(8+(int)i*5,48,3,5,true,true);
}
void boot_animation_draw(void){
 char line[32];
 const char *version=esp_app_get_description()->version;
 display_text(5,0,"RF MONITOR BIOS",false);
 snprintf(line,sizeof(line),"FW %.10s / BOOT",version);
 display_text(5,8,line,false);
 display_rect(0,15,128,1,true,true);
 if(phase==IDENTIFY){
  const char *msg="INITIALIZING SYSTEM";
  unsigned n=(unsigned)(elapsed_ms/35);if(n>strlen(msg))n=strlen(msg);
  snprintf(line,sizeof(line),"%.*s",(int)n,msg);
  display_text(5,24,line,false);
  if((elapsed_ms/250)%2==0)display_rect(5+(int)n*6,31,5,1,true,true);
 }else if(phase==PROCESSOR){
  display_text(5,21,"CPU: XTENSA LX6",false);
  snprintf(line,sizeof(line),"%u CORE / %uMHZ",cores,cpu_mhz);
  display_text(5,32,line,false);
 }else if(phase==MEMORY){
  snprintf(line,sizeof(line),"HEAP %lu KB",(unsigned long)xPortGetFreeHeapSize()/1024);
  display_text(5,19,line,false);
  if(flash_valid)snprintf(line,sizeof(line),"FLASH %lu MB",(unsigned long)flash_bytes/1048576);
  else snprintf(line,sizeof(line),"FLASH UNKNOWN");
  display_text(5,29,line,false);
  display_rect(5,40,(int)((elapsed_ms-1500)*118/1000),2,true,true);
 }else if(phase==COMPONENTS){
  const char *names[]={"OLED","INPUT","ADC","NVS","WIFI","BLE","RF1","WEB"};
  const char *results[]={status(state.oled),status(state.input),status(state.adc),
   status(state.nvs),status(state.wifi),status(state.ble),status(state.rf),
   state.web_enabled?status(state.web):"OFF"};
  unsigned upto=(unsigned)((elapsed_ms-2500)*8/1500);
  if(upto>7)upto=7;
  unsigned first=upto>=2?upto-2:0;
  for(unsigned row=0;row<3 && first+row<8;row++){
   unsigned i=first+row;
   snprintf(line,sizeof(line),"%-6s [%s]",names[i],i<=upto?results[i]:"WAIT");
   display_text(5,18+(int)row*9,line,false);
  }
 }else if(phase==FINISH){
  display_text(5,20,warning?"BOOT WITH WARNINGS":"SYSTEM READY",false);
  display_text(5,31,"PRESS SELECT",false);
 }
 unsigned pct=phase==IDENTIFY?(unsigned)(elapsed_ms*15/800):
              phase==PROCESSOR?15+(unsigned)((elapsed_ms-800)*15/700):
              phase==MEMORY?30+(unsigned)((elapsed_ms-1500)*20/1000):
              phase==COMPONENTS?50+(unsigned)((elapsed_ms-2500)*40/1500):
              90+(unsigned)((elapsed_ms-4000)*10/800);
 if(pct>100)pct=100;
 progress(pct);
 snprintf(line,sizeof(line),"%u%%",pct);display_text(91,57,line,false);
}
