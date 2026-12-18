/* SPDX-License-Identifier: Apache-2.0
 * 中文：WiFi连接与SNTP均由短轮询推进，失败/取消先释放无线，控制层再决定提交时钟。
 * English: short polls advance WiFi/SNTP; failures and cancellation release radio before the controller decides to commit time. */
#include "device_time.h"
#include "pn_network_store.h"
#include "esp_netif_sntp.h"
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>
#include <time.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif
typedef struct {
 pn_device_time_state_t state;
 pn_device_wifi_t wifi;
 pn_device_wifi_config_t config;
 uint64_t deadline;
 bool started,sntp,automatic;
 atomic_bool cancel;
#ifdef ESP_PLATFORM
 pn_device_time_state_t published;
 bool worker_started;
#endif
} time_sync_t;
static void wipe(time_sync_t *s){volatile unsigned char *p=(volatile unsigned char *)&s->config;for(size_t i=0;i<sizeof s->config;i++)p[i]=0;}
static void finish(time_sync_t *s,pn_status_t cause,int sdk){s->state.phase=PN_TIME_STOPPING;s->state.error=cause;s->state.sdk_error=sdk;}
static void cleanup(time_sync_t *s){
 if(s->sntp){esp_netif_sntp_deinit();s->sntp=false;}
 if(pn_device_wifi_close(&s->wifi)!=PN_OK)return;
 wipe(s);s->state.released=true;
 if(atomic_load(&s->cancel)){
  s->state.phase=PN_TIME_CANCELLED;
  s->state.error=PN_CANCELLED;
 }else s->state.phase=s->state.error==PN_OK?PN_TIME_SUCCEEDED:PN_TIME_FAILED;
 if(s->state.phase!=PN_TIME_SUCCEEDED)s->state.utc=0;
}
static pn_status_t open_time(pn_device_time_t *out,const pn_device_wifi_config_t *config,bool automatic){
 if(!out || !config || config->mode!=PN_WIFI_STA || !memchr(config->ssid,0,sizeof config->ssid) || !memchr(config->password,0,sizeof config->password))return PN_INVALID;
 if(out->impl)return PN_BUSY;
 pn_network_credentials_t credentials;memcpy(credentials.ssid,config->ssid,sizeof credentials.ssid);memcpy(credentials.password,config->password,sizeof credentials.password);
 pn_status_t valid=pn_network_validate(&credentials,false);pn_network_wipe(&credentials);if(valid!=PN_OK)return valid;
#ifdef ESP_PLATFORM
 time_sync_t *s=heap_caps_malloc(sizeof *s,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
 time_sync_t *s=malloc(sizeof *s);
#endif
 if(!s)return PN_NO_MEMORY;
 *s=(time_sync_t){.state={.phase=PN_TIME_CONNECTING},.config=*config,.automatic=automatic};
 atomic_init(&s->cancel,false);
#ifdef ESP_PLATFORM
 s->published=s->state;
#endif
 out->impl=s;
 return PN_OK;
}
pn_status_t pn_device_time_open(pn_device_time_t *out,const pn_device_wifi_config_t *config){
 return open_time(out,config,false);
}
pn_status_t pn_device_time_open_auto(pn_device_time_t *out,const pn_device_wifi_config_t *config){
 return open_time(out,config,true);
}
static pn_status_t advance(time_sync_t *s,uint64_t now){
 if(s->state.released)return PN_OK;
 if(atomic_load(&s->cancel) && s->state.phase!=PN_TIME_STOPPING)finish(s,PN_CANCELLED,ESP_OK);
 if(s->state.phase==PN_TIME_STOPPING){cleanup(s);return PN_OK;}
 if(!s->started){s->started=true;pn_status_t status=s->automatic?pn_device_wifi_open_idle(&s->wifi,&s->config):pn_device_wifi_open(&s->wifi,&s->config);wipe(s);if(status!=PN_OK){finish(s,status,ESP_FAIL);cleanup(s);return PN_OK;}}
 pn_status_t status=pn_device_wifi_poll(&s->wifi);pn_device_wifi_state_t network={0};
 pn_status_t snapshot=pn_device_wifi_state(&s->wifi,&network);if(status==PN_OK)status=snapshot;
 if(status!=PN_OK){finish(s,status,network.error);cleanup(s);return PN_OK;}
 if(s->state.phase==PN_TIME_CONNECTING && network.phase==PN_WIFI_READY){
  esp_sntp_config_t config=ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
  esp_err_t error=esp_netif_sntp_init(&config);
  if(error!=ESP_OK){finish(s,PN_IO,error);cleanup(s);return PN_OK;}
  s->sntp=true;s->deadline=now+12000u;s->state.phase=PN_TIME_WAITING;
 }
 if(s->state.phase==PN_TIME_WAITING){
  // 0 ticks不阻塞UI，只有收到本次SNTP确认才采纳UTC；不拿旧系统时钟冒充成功。 / Zero ticks never blocks UI; accept UTC only after this SNTP confirmation, never from an old system clock alone.
  esp_err_t error=esp_netif_sntp_sync_wait(0);
  if(error==ESP_OK){time_t utc=time(NULL);if(utc<1704067200 || (uint64_t)utc>4102444799u)finish(s,PN_CORRUPT,ESP_FAIL);else{s->state.utc=(uint32_t)utc;s->state.acquired_ms=now;finish(s,PN_OK,ESP_OK);}cleanup(s);}
  else if(error!=ESP_ERR_TIMEOUT && error!=ESP_ERR_NOT_FINISHED){finish(s,PN_IO,error);cleanup(s);}
  else if(now>=s->deadline){finish(s,PN_IO,ESP_ERR_TIMEOUT);cleanup(s);}
 }
 return PN_OK;
}
#ifdef ESP_PLATFORM
// Internal lock protects only the published copy. SDK calls stay in the worker.
static portMUX_TYPE snapshot_lock=portMUX_INITIALIZER_UNLOCKED;
static void time_worker(void *ctx){
 time_sync_t *s=ctx;
 for(;;){
  (void)advance(s,(uint64_t)esp_timer_get_time()/1000u);
  bool released=s->state.released;
  portENTER_CRITICAL(&snapshot_lock);
  s->published=s->state;
  portEXIT_CRITICAL(&snapshot_lock);
  if(released)break;
  vTaskDelay(pdMS_TO_TICKS(100));
 }
 vTaskDelete(NULL);
}
#endif
pn_status_t pn_device_time_poll(pn_device_time_t *out,uint64_t now){
 if(!out || !out->impl)return PN_INVALID;
 time_sync_t *s=out->impl;
#ifdef ESP_PLATFORM
 (void)now;
 if(!s->worker_started && !s->published.released){
  if(atomic_load(&s->cancel)){
   wipe(s);
   s->published=(pn_device_time_state_t){.released=true,.phase=PN_TIME_CANCELLED,.error=PN_CANCELLED};
  }else if(xTaskCreatePinnedToCore(time_worker,"pn_clock",8192,s,3,NULL,0)==pdPASS)s->worker_started=true;
  else{
   wipe(s);
   s->published=(pn_device_time_state_t){.released=true,.phase=PN_TIME_FAILED,.error=PN_NO_MEMORY};
  }
 }
 return PN_OK;
#else
 return advance(s,now);
#endif
}
pn_status_t pn_device_time_request_stop(pn_device_time_t *out){
 if(!out || !out->impl)return PN_INVALID;
 time_sync_t *s=out->impl;
 atomic_store(&s->cancel,true);
 return PN_OK;
}
pn_status_t pn_device_time_state(const pn_device_time_t *out,pn_device_time_state_t *state){
 if(!out || !out->impl || !state)return PN_INVALID;
 const time_sync_t *s=out->impl;
#ifdef ESP_PLATFORM
 portENTER_CRITICAL(&snapshot_lock);
 *state=s->published;
 portEXIT_CRITICAL(&snapshot_lock);
#else
 *state=s->state;
#endif
 return PN_OK;
}
pn_status_t pn_device_time_close(pn_device_time_t *out){
 if(!out)return PN_INVALID;
 if(!out->impl)return PN_OK;
 pn_device_time_state_t state;
 if(pn_device_time_state(out,&state)!=PN_OK || !state.released)return PN_BUSY;
 time_sync_t *s=out->impl;
 wipe(s);
#ifdef ESP_PLATFORM
 heap_caps_free(s);
#else
 free(s);
#endif
 out->impl=NULL;
 return PN_OK;
}
