#include "web.h"
#include "service.h"
#include "esp_http_server.h"
#include "cJSON.h"
#include <string.h>
#include <stdlib.h>

static char secret[65];
static monitor_status_fn status_fn;
static bool authorized(httpd_req_t *r){
 char token[sizeof(secret)]={0};
 if(httpd_req_get_hdr_value_str(r,"X-Admin-Token",token,sizeof(token))!=ESP_OK)return false;
 size_t length=strlen(secret);
 if(!length || strlen(token)!=length)return false;
 unsigned diff=0;for(size_t i=0;i<length;i++)diff|=(unsigned char)(token[i]^secret[i]);
 return diff==0;
}
static esp_err_t deny(httpd_req_t *r){
 httpd_resp_set_status(r,"401 Unauthorized");return httpd_resp_send(r,"Unauthorized",HTTPD_RESP_USE_STRLEN);
}
static esp_err_t status_get(httpd_req_t *r){
 if(!authorized(r))return deny(r);
 char body[256];if(status_fn)status_fn(body,sizeof(body));else strcpy(body,"{}");
 httpd_resp_set_type(r,"application/json");return httpd_resp_send(r,body,HTTPD_RESP_USE_STRLEN);
}
static esp_err_t details_get(httpd_req_t *r){
 if(!authorized(r))return deny(r);
 char *body=service_details();if(!body)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Memory");
 httpd_resp_set_type(r,"application/json");
 esp_err_t e=httpd_resp_send(r,body,HTTPD_RESP_USE_STRLEN);cJSON_free(body);return e;
}
static esp_err_t command_post(httpd_req_t *r){
 if(!authorized(r))return deny(r);
 char body[256]={0};
 if(r->content_len==0 || r->content_len>=sizeof(body))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Size");
 size_t used=0;
 while(used<r->content_len){
  int n=httpd_req_recv(r,body+used,r->content_len-used);
  if(n<=0)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Body");
  used+=(size_t)n;
 }
 cJSON *j=cJSON_Parse(body);service_command_t cmd={0};bool valid=false;
 if(j){
  const cJSON *action=cJSON_GetObjectItemCaseSensitive(j,"action");
  const char *names[]={"scan","ble_start","ble_stop","connect","mdns","ssdp","","mode","boot","gateway","storage_retry"};
  if(cJSON_IsString(action)){
   for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);i++)if(i!=CMD_RF_TEST && strcmp(action->valuestring,names[i])==0){cmd.action=i;valid=true;break;}
  }
  if(valid && (cmd.action==CMD_MODE || cmd.action==CMD_BOOT)){
   const cJSON *v=cJSON_GetObjectItemCaseSensitive(j,"value");
   if(!cJSON_IsNumber(v) || v->valuedouble!=v->valueint || v->valueint<0 ||
      v->valueint>(cmd.action==CMD_MODE?2:1))valid=false;
   else cmd.value=v->valueint;
  }
  if(valid && cmd.action==CMD_CONNECT){
   const cJSON *ss=cJSON_GetObjectItemCaseSensitive(j,"ssid"),*pw=cJSON_GetObjectItemCaseSensitive(j,"password");
   if(!cJSON_IsString(ss) || strlen(ss->valuestring)==0 || strlen(ss->valuestring)>32 ||
      (pw && (!cJSON_IsString(pw) || strlen(pw->valuestring)>64)))valid=false;
   else {strcpy(cmd.ssid,ss->valuestring);if(pw)strcpy(cmd.password,pw->valuestring);}
  }
 }
 cJSON_Delete(j);memset(body,0,sizeof(body));
 esp_err_t e=valid?service_submit(&cmd):ESP_ERR_INVALID_ARG;
 memset(&cmd,0,sizeof(cmd));
 if(e!=ESP_OK)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid or busy");
 httpd_resp_set_status(r,"202 Accepted");return httpd_resp_send(r,"Queued",HTTPD_RESP_USE_STRLEN);
}
static esp_err_t home_get(httpd_req_t *r){
 httpd_resp_set_type(r,"text/html");
 return httpd_resp_send(r,
 "<!doctype html><meta charset=utf-8><title>ESP32-RF-Monitor</title>"
 "<h1>ESP32-RF-Monitor</h1><input id=t type=password placeholder='Admin password'>"
 "<button onclick='refreshData()'>Status</button><p>"
 "<button onclick=\"cmd('scan')\">Wi-Fi scan</button>"
 "<button onclick=\"cmd('ble_start')\">BLE start</button>"
 "<button onclick=\"cmd('ble_stop')\">BLE stop</button>"
 "<button onclick=\"cmd('storage_retry')\">Retry storage</button>"
 "<button onclick=\"cmd('gateway')\">Gateway TCP 80</button>"
 "<button onclick=\"cmd('mdns')\">mDNS</button><button onclick=\"cmd('ssdp')\">SSDP</button>"
 "</p>"
 "<p>Mode <select id=m><option value=0>OLED</option><option value=1>Web</option><option value=2>Both</option></select>"
 "<button onclick=\"if(confirm('Restart?'))cmd('mode',{value:Number(m.value)})\">Save mode</button>"
 "<button onclick=\"cmd('boot',{value:1})\">BIOS on</button>"
 "<button onclick=\"cmd('boot',{value:0})\">BIOS off</button></p>"
 "<input id=s placeholder=SSID><input id=p type=password placeholder=Password>"
 "<button onclick=\"cmd('connect',{ssid:s.value,password:p.value});p.value=''\">Connect</button><pre id=o></pre>"
 "<script>async function refreshData(){let r=await fetch('/api/details',{headers:{'X-Admin-Token':t.value}});o.textContent=await r.text()}"
 "async function cmd(action,extra={}){let r=await fetch('/api/command',{method:'POST',headers:{'X-Admin-Token':t.value,'Content-Type':'application/json'},body:JSON.stringify({action,...extra})});o.textContent=await r.text()}</script>",
 HTTPD_RESP_USE_STRLEN);
}
esp_err_t monitor_web_start(const char *token,monitor_status_fn callback){
 if(!token || !*token || strlen(token)>=sizeof(secret))return ESP_ERR_INVALID_ARG;
 memset(secret,0,sizeof(secret));memcpy(secret,token,strlen(token));status_fn=callback;
 httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();cfg.stack_size=8192;cfg.server_port=80;httpd_handle_t server=NULL;
 esp_err_t e=httpd_start(&server,&cfg);if(e!=ESP_OK)return e;
 httpd_uri_t routes[]={
  {.uri="/",.method=HTTP_GET,.handler=home_get},
  {.uri="/api/status",.method=HTTP_GET,.handler=status_get},
  {.uri="/api/details",.method=HTTP_GET,.handler=details_get},
  {.uri="/api/command",.method=HTTP_POST,.handler=command_post}};
 for(unsigned i=0;i<sizeof(routes)/sizeof(routes[0]);i++){
  e=httpd_register_uri_handler(server,&routes[i]);if(e!=ESP_OK){httpd_stop(server);return e;}
 }
 return ESP_OK;
}
