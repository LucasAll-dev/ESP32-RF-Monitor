#include "storage.h"
#include "esp_partition.h"
#include "esp_spiffs.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>

#define BASE "/spiffs"
#define PATH_CAP 48
#define LOG_LIMIT (16*1024)
#define LOG_FILES 3
#define BATCH_CAP 768
#define EVENT_LEN 64
#define EVENT_COUNT 32
static const char *tag="storage";
static const char prefixes[]={'l','w','b','r','d'};
static const size_t limits[]={64*1024,128*1024,128*1024,128*1024,64*1024};
static portMUX_TYPE spin=portMUX_INITIALIZER_UNLOCKED;
static const char *state="not_probed";
static StaticSemaphore_t mutex_data;
static SemaphoreHandle_t mutex;
static StaticQueue_t queue_data;
static uint8_t queue_bytes[EVENT_COUNT*EVENT_LEN];
static QueueHandle_t queue;
static char recent[16][EVENT_LEN];
static unsigned recent_next,recent_count,dropped;
static char batch[BATCH_CAP];
static size_t batch_len;
static unsigned log_index;
static storage_info_t cached;
static esp_err_t cached_error=ESP_ERR_INVALID_STATE;
static const char *test_state="not_run";
const char *storage_test_state(void){return test_state;}

static void set_state(const char *s){
 portENTER_CRITICAL(&spin);state=s;portEXIT_CRITICAL(&spin);
}
const char *storage_state(void){
 portENTER_CRITICAL(&spin);const char *s=state;portEXIT_CRITICAL(&spin);return s;
}
bool storage_ready(void){return strcmp(storage_state(),"mounted")==0;}
static bool take(void){
 return mutex && xSemaphoreTake(mutex,pdMS_TO_TICKS(1000))==pdTRUE;
}
static void give(void){xSemaphoreGive(mutex);}
static esp_err_t path_for(char *out,storage_category_t cat,const char *name){
 if((unsigned)cat>=STORAGE_CATEGORY_COUNT || !name)return ESP_ERR_INVALID_ARG;
 size_t n=strlen(name);
 if(!n || n>20)return ESP_ERR_INVALID_ARG;
 for(size_t i=0;i<n;i++){
  char c=name[i];
  if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'))
   return ESP_ERR_INVALID_ARG;
 }
 snprintf(out,PATH_CAP,BASE "/%c_%s",prefixes[cat],name);
 return ESP_OK;
}
static esp_err_t category_size(storage_category_t cat,size_t *total){
 DIR *dir=opendir(BASE);if(!dir)return ESP_FAIL;
 *total=0;struct dirent *entry;
 while((entry=readdir(dir))!=NULL){
  if(entry->d_name[0]!=prefixes[cat] || entry->d_name[1]!='_')continue;
  char path[PATH_CAP];struct stat st;
  int n=snprintf(path,sizeof(path),BASE "/%s",entry->d_name);
  if(n<0 || (size_t)n>=sizeof(path) || stat(path,&st)!=0 || st.st_size<0){
   closedir(dir);return ESP_FAIL;
  }
  *total+=(size_t)st.st_size;
 }
 closedir(dir);return ESP_OK;
}
static esp_err_t file_size(const char *path,size_t *size){
 struct stat st;
 if(stat(path,&st)==0){*size=(size_t)st.st_size;return ESP_OK;}
 if(errno==ENOENT){*size=0;return ESP_OK;}
 return ESP_FAIL;
}
static esp_err_t write_locked(storage_category_t cat,const char *path,const void *buf,size_t size,bool append){
 size_t used=0,old=0;
 if(category_size(cat,&used)!=ESP_OK || file_size(path,&old)!=ESP_OK)return ESP_FAIL;
 size_t retained=append?old:0;
 if(size>limits[cat] || retained>limits[cat]-size ||
    used<old || used-old>limits[cat]-(retained+size))return ESP_ERR_NO_MEM;
 FILE *f=fopen(path,append?"ab":"wb");
 if(!f)return errno==ENOSPC?ESP_ERR_NO_MEM:ESP_FAIL;
 bool ok=fwrite(buf,1,size,f)==size;
 if(fflush(f)!=0)ok=false;
 if(fclose(f)!=0)ok=false;
 return ok?ESP_OK:(errno==ENOSPC?ESP_ERR_NO_MEM:ESP_FAIL);
}
esp_err_t storage_read(storage_category_t cat,const char *name,void *buf,size_t cap,size_t *n){
 char path[PATH_CAP];esp_err_t e=path_for(path,cat,name);
 if(e!=ESP_OK || !buf || !n)return ESP_ERR_INVALID_ARG;
 *n=0;if(!storage_ready())return ESP_ERR_INVALID_STATE;
 if(!take())return ESP_ERR_TIMEOUT;
 FILE *f=fopen(path,"rb");
 if(!f)e=errno==ENOENT?ESP_ERR_NOT_FOUND:ESP_FAIL;
 else{
  *n=fread(buf,1,cap,f);
  if(ferror(f))e=ESP_FAIL;
  else if(fgetc(f)!=EOF)e=ESP_ERR_INVALID_SIZE;
  fclose(f);
 }
 give();return e;
}
static esp_err_t write_file(storage_category_t cat,const char *name,const void *buf,size_t size,bool append){
 char path[PATH_CAP];esp_err_t e=path_for(path,cat,name);
 if(e!=ESP_OK || !buf || !size)return ESP_ERR_INVALID_ARG;
 if(!storage_ready())return ESP_ERR_INVALID_STATE;
 if(!take())return ESP_ERR_TIMEOUT;
 e=write_locked(cat,path,buf,size,append);give();return e;
}
esp_err_t storage_write(storage_category_t c,const char *n,const void *b,size_t s){return write_file(c,n,b,s,false);}
esp_err_t storage_append(storage_category_t c,const char *n,const void *b,size_t s){return write_file(c,n,b,s,true);}
esp_err_t storage_delete(storage_category_t cat,const char *name){
 if(cat!=STORAGE_DIAGNOSTIC || !name || strcmp(name,"verify_tmp")!=0)return ESP_ERR_INVALID_ARG;
 char path[PATH_CAP];esp_err_t e=path_for(path,cat,name);
 if(e!=ESP_OK)return e;
 if(!storage_ready())return ESP_ERR_INVALID_STATE;
 if(!take())return ESP_ERR_TIMEOUT;
 if(unlink(path)!=0)e=errno==ENOENT?ESP_ERR_NOT_FOUND:ESP_FAIL;
 give();return e;
}
esp_err_t storage_info(storage_info_t *info){
 if(!info)return ESP_ERR_INVALID_ARG;
 memset(info,0,sizeof(*info));
 portENTER_CRITICAL(&spin);info->dropped_events=dropped;portEXIT_CRITICAL(&spin);
 if(!storage_ready())return ESP_ERR_INVALID_STATE;
 if(!take())return ESP_ERR_TIMEOUT;
 esp_err_t e=esp_spiffs_info("spiffs",&info->total,&info->used);
 if(e==ESP_OK && info->total>=info->used)info->available=info->total-info->used;
 give();return e;
}
void storage_info_refresh(void){
 static bool reported;
 storage_info_t info;esp_err_t e=storage_info(&info);
 if(e==ESP_OK && !reported){
  ESP_LOGI(tag,"SPIFFS total=%u used=%u available=%u bytes",
           (unsigned)info.total,(unsigned)info.used,(unsigned)info.available);
  reported=true;
 }
 portENTER_CRITICAL(&spin);cached=info;cached_error=e;portEXIT_CRITICAL(&spin);
}
esp_err_t storage_cached_info(storage_info_t *info){
 if(!info)return ESP_ERR_INVALID_ARG;
 portENTER_CRITICAL(&spin);*info=cached;esp_err_t e=cached_error;portEXIT_CRITICAL(&spin);
 return e;
}
void storage_event(const char *event){
 if(!event)return;
 char line[EVENT_LEN]={0};
 snprintf(line,sizeof(line),"%lld %s",esp_timer_get_time()/1000000,event);
 portENTER_CRITICAL(&spin);
 memcpy(recent[recent_next],line,sizeof(line));
 recent_next=(recent_next+1)%16;if(recent_count<16)recent_count++;
 portEXIT_CRITICAL(&spin);
 if(!queue || xQueueSend(queue,line,0)!=pdTRUE){
  portENTER_CRITICAL(&spin);dropped++;portEXIT_CRITICAL(&spin);
 }
}
void storage_recent(char *out,size_t size){
 if(!out || !size)return;
 char copy[16][EVENT_LEN];unsigned n,first;
 portENTER_CRITICAL(&spin);
 memcpy(copy,recent,sizeof(copy));n=recent_count;first=(recent_next+16-n)%16;
 portEXIT_CRITICAL(&spin);
 size_t used=0;out[0]=0;
 for(unsigned i=0;i<n;i++){
  int w=snprintf(out+used,size-used,"%s\n",copy[(first+i)%16]);
  if(w<0 || (size_t)w>=size-used)break;
  used+=(size_t)w;
 }
}
/* Called only by the service worker. Existing files are never removed at mount.
   Rotation replaces only the three reserved log slots when a slot is full. */
void storage_flush_due(void){
 static int64_t last_flush, retry_after;
 int64_t now=esp_timer_get_time();
 if(!queue || !storage_ready() || now<retry_after)return;
 char line[EVENT_LEN];
 while(batch_len+EVENT_LEN<=sizeof(batch) && xQueueReceive(queue,line,0)==pdTRUE){
  size_t n=strnlen(line,EVENT_LEN-1);
  memcpy(batch+batch_len,line,n);batch_len+=n;batch[batch_len++]='\n';
 }
 if(!batch_len || (batch_len<BATCH_CAP/2 && now-last_flush<30000000) || !take())return;
 char path[PATH_CAP],name[16];size_t size=0;
 snprintf(name,sizeof(name),"events%u",log_index);
 path_for(path,STORAGE_LOG,name);
 esp_err_t e=file_size(path,&size);
 if(e==ESP_OK && size+batch_len>LOG_LIMIT){
  log_index=(log_index+1)%LOG_FILES;
  snprintf(name,sizeof(name),"events%u",log_index);path_for(path,STORAGE_LOG,name);
  e=write_locked(STORAGE_LOG,path,batch,batch_len,false);
 }else if(e==ESP_OK)e=write_locked(STORAGE_LOG,path,batch,batch_len,true);
 give();
 if(e==ESP_OK){batch_len=0;last_flush=now;}
 else {retry_after=now+30000000;ESP_LOGW(tag,"Log batch retained: %s",esp_err_to_name(e));}
}
void storage_probe(void){
 if(!mutex)mutex=xSemaphoreCreateMutexStatic(&mutex_data);
 if(!queue)queue=xQueueCreateStatic(EVENT_COUNT,EVENT_LEN,queue_bytes,&queue_data);
 if(!take())return;
 if(storage_ready()){give();return;}
 const esp_partition_t *p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                         ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"spiffs");
 if(!p){set_state("partition_missing");give();return;}
 ESP_LOGI(tag,"SPIFFS label=%s offset=0x%lx size=0x%lx encrypted=%d",
          p->label,(unsigned long)p->address,(unsigned long)p->size,p->encrypted);
 if(p->address!=0x290000 || p->size!=0x170000 || p->encrypted){
  set_state("partition_mismatch");give();return;
 }
 uint8_t buf[256];bool erased=true;
 for(size_t off=0;off<4096;off+=sizeof(buf)){
  if(esp_partition_read(p,off,buf,sizeof(buf))!=ESP_OK){
   set_state("read_failed");give();return;
  }
  for(size_t i=0;i<sizeof(buf);i++)if(buf[i]!=0xff){erased=false;break;}
  if(!erased)break;
 }
 if(erased){set_state("erased_header");give();ESP_LOGW(tag,"Erased header; no format");return;}
 esp_vfs_spiffs_conf_t cfg={.base_path=BASE,.partition_label="spiffs",
                          .max_files=4,.format_if_mount_failed=false};
 esp_err_t e=esp_vfs_spiffs_register(&cfg);
 if(e!=ESP_OK){
  set_state("mount_failed");give();ESP_LOGW(tag,"Mount failed: %s",esp_err_to_name(e));return;
 }
 set_state("mounted");
 /* Resume the newest slot by modification time, if present. */
 time_t newest=0;
 for(unsigned i=0;i<LOG_FILES;i++){
  char name[16],path[PATH_CAP];struct stat st;
  snprintf(name,sizeof(name),"events%u",i);path_for(path,STORAGE_LOG,name);
  if(stat(path,&st)==0 && st.st_mtime>=newest){newest=st.st_mtime;log_index=i;}
 }
 give();
 ESP_LOGI(tag,"SPIFFS mounted; controlled writes enabled");
}

/* Run from the service worker, never from the display task. A known marker
   survives reboot. Existing unknown content is never replaced or deleted. */
void storage_self_test(void){
 if(!storage_ready()){test_state="offline";return;}
 static const char marker[]="monitor-storage-check-v1";
 char buf[64];size_t n=0;
 esp_err_t e=storage_read(STORAGE_DIAGNOSTIC,"verify_boot",buf,sizeof(buf),&n);
 if(e==ESP_OK){
  test_state=(n==sizeof(marker)-1 && memcmp(buf,marker,n)==0)?"persist_ok":"marker_mismatch";
  ESP_LOGI(tag,"Storage test: %s",test_state);return;
 }
 if(e!=ESP_ERR_NOT_FOUND){test_state="read_failed";return;}
 e=storage_write(STORAGE_DIAGNOSTIC,"verify_boot",marker,sizeof(marker)-1);
 if(e!=ESP_OK){test_state="write_failed";return;}
 e=storage_read(STORAGE_DIAGNOSTIC,"verify_boot",buf,sizeof(buf),&n);
 if(e!=ESP_OK || n!=sizeof(marker)-1 || memcmp(buf,marker,n)!=0){
  test_state="verify_failed";return;
 }
 /* Exercise append and deletion only for a file confirmed absent. */
 e=storage_read(STORAGE_DIAGNOSTIC,"verify_tmp",buf,sizeof(buf),&n);
 if(e!=ESP_ERR_NOT_FOUND){test_state="temp_exists";return;}
 e=storage_write(STORAGE_DIAGNOSTIC,"verify_tmp","ab",2);
 if(e!=ESP_OK){test_state="temp_write_failed";return;}
 e=storage_append(STORAGE_DIAGNOSTIC,"verify_tmp","cd",2);
 if(e==ESP_OK)e=storage_read(STORAGE_DIAGNOSTIC,"verify_tmp",buf,sizeof(buf),&n);
 bool ok=e==ESP_OK && n==4 && memcmp(buf,"abcd",4)==0;
 esp_err_t del=storage_delete(STORAGE_DIAGNOSTIC,"verify_tmp");
 test_state=ok && del==ESP_OK?"write_read_ok":"temp_test_failed";
 ESP_LOGI(tag,"Storage test: %s",test_state);
}
