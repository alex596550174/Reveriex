/* SPDX-License-Identifier: Apache-2.0
 * Run the firmware worker with a deterministic scheduler and Wi-Fi SDK doubles. */
#define PN_CLOCK_WORKER_TEST
#include "test_device_time.c"
#define pdPASS 1

typedef pthread_mutex_t portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED PTHREAD_MUTEX_INITIALIZER
#define portENTER_CRITICAL(mux) ((void)pthread_mutex_lock(mux))
#define portEXIT_CRITICAL(mux) ((void)pthread_mutex_unlock(mux))
static bool deny_idle_radio;
static unsigned idle_requests;
static pn_status_t request_idle_radio(pn_device_wifi_t *wifi,const pn_device_wifi_config_t *config){
    idle_requests++;
    return deny_idle_radio?PN_BUSY:pn_device_wifi_open_idle(wifi,config);
}
#define pn_device_wifi_open_idle request_idle_radio
#define ESP_PLATFORM 1
#include "../../main/device_time.c"
#undef ESP_PLATFORM
#undef pn_device_wifi_open_idle

#include "device_ble.h"
static bool delay_rf_release;
static unsigned release_requests;
static bool fixture_release_radio(void){
    release_requests++;
    return !delay_rf_release;
}
#define pn_device_ble_wifi_release fixture_release_radio
#include "../../main/device_wifi.c"
#undef pn_device_ble_wifi_release

static pthread_mutex_t schedule_lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t schedule_changed=PTHREAD_COND_INITIALIZER;
static pthread_t thread;
static void (*task_entry)(void *);
static void *task_context;
static unsigned pauses;
static bool advance_task,task_exited,fail_spawn;

static void park(void){
    pthread_mutex_lock(&schedule_lock);
    pauses++;
    pthread_cond_broadcast(&schedule_changed);
    while(!advance_task)pthread_cond_wait(&schedule_changed,&schedule_lock);
    advance_task=false;
    pthread_mutex_unlock(&schedule_lock);
}
static void *task_runner(void *unused){
    (void)unused;
    park();
    task_entry(task_context);
    return NULL;
}
int xTaskCreatePinnedToCore(void (*entry)(void *),const char *name,unsigned stack,void *ctx,unsigned priority,void *handle,int core){
    assert(!strcmp(name,"pn_clock") && stack>=6144 && priority && !handle && core==0);
    if(fail_spawn)return 0;
    task_entry=entry;
    task_context=ctx;
    task_exited=false;
    pauses=0;
    assert(!pthread_create(&thread,NULL,task_runner,NULL));
    return pdPASS;
}
void vTaskDelay(unsigned ticks){assert(ticks==100);park();}
void vTaskDelete(void *handle){
    assert(!handle);
    pthread_mutex_lock(&schedule_lock);
    task_exited=true;
    pthread_cond_broadcast(&schedule_changed);
    pthread_mutex_unlock(&schedule_lock);
}
static void wait_parked(void){
    pthread_mutex_lock(&schedule_lock);
    while(!pauses)pthread_cond_wait(&schedule_changed,&schedule_lock);
    pthread_mutex_unlock(&schedule_lock);
}
static void run_one_poll(void){
    pthread_mutex_lock(&schedule_lock);
    unsigned before=pauses;
    advance_task=true;
    pthread_cond_broadcast(&schedule_changed);
    while(!task_exited && pauses==before)pthread_cond_wait(&schedule_changed,&schedule_lock);
    pthread_mutex_unlock(&schedule_lock);
}
int main(void){
    pn_device_time_t sync={0};
    pn_device_wifi_config_t config={.mode=PN_WIFI_STA,.ssid="home",.password="password123"};
    assert(pn_device_time_open_auto(&sync,&config)==PN_OK);
    assert(pn_device_time_request_stop(&sync)==PN_OK);
    assert(pn_device_time_poll(&sync,now)==PN_OK && !idle_requests);
    assert(snapshot(&sync).released && snapshot(&sync).phase==PN_TIME_CANCELLED);
    assert(pn_device_time_close(&sync)==PN_OK);

    deny_idle_radio=true;
    assert(pn_device_time_open_auto(&sync,&config)==PN_OK && pn_device_time_poll(&sync,now)==PN_OK);
    wait_parked();
    assert(!initialized && !idle_requests && pn_device_time_close(&sync)==PN_BUSY);
    run_one_poll();
    assert(task_exited && !initialized && idle_requests==1 && snapshot(&sync).error==PN_BUSY);
    assert(pn_device_time_close(&sync)==PN_OK && !pthread_join(thread,NULL));

    deny_idle_radio=false;
    assert(pn_device_time_open_auto(&sync,&config)==PN_OK && pn_device_time_poll(&sync,now)==PN_OK);
    wait_parked();
    run_one_poll();
    assert(initialized && !snapshot(&sync).released && pn_device_time_close(&sync)==PN_BUSY);
    fail_stop=true;
    assert(pn_device_time_request_stop(&sync)==PN_OK);
    run_one_poll();
    assert(initialized && snapshot(&sync).phase==PN_TIME_STOPPING && !snapshot(&sync).released);
    assert(pn_device_time_close(&sync)==PN_BUSY && pn_device_time_poll(&sync,now)==PN_OK);
    fail_stop=false;
    delay_rf_release=true;
    run_one_poll();
    assert(!initialized && !task_exited && release_requests==1);
    assert(!snapshot(&sync).released && pn_device_time_close(&sync)==PN_BUSY);
    delay_rf_release=false;
    run_one_poll();
    assert(release_requests==2);
    assert(task_exited && !initialized && snapshot(&sync).released);
    assert(snapshot(&sync).phase==PN_TIME_CANCELLED && !snapshot(&sync).utc);
    assert(pn_device_time_close(&sync)==PN_OK && !pthread_join(thread,NULL));

    assert(pn_device_time_open_auto(&sync,&config)==PN_OK && pn_device_time_poll(&sync,now)==PN_OK);
    wait_parked();
    run_one_poll();
    esp_netif_ip_info_t ip={0};
    ip_event_got_ip_t got={.ip_info=ip};
    got.ip_info.ip.addr=1;
    ip_handler(ip_context,IP_EVENT,IP_EVENT_STA_GOT_IP,&got);
    run_one_poll();
    assert(snapshot(&sync).phase==PN_TIME_WAITING);
    ntp_wait=ESP_OK;
    run_one_poll();
    assert(task_exited && snapshot(&sync).phase==PN_TIME_SUCCEEDED && snapshot(&sync).utc==(uint32_t)utc);
    assert(pn_device_time_close(&sync)==PN_OK && !pthread_join(thread,NULL));

    fail_spawn=true;
    assert(pn_device_time_open_auto(&sync,&config)==PN_OK && pn_device_time_poll(&sync,now)==PN_OK);
    assert(snapshot(&sync).released && snapshot(&sync).error==PN_NO_MEMORY);
    assert(!initialized && pn_device_time_close(&sync)==PN_OK && !allocations);
    puts("Clock worker: deferred SDK work, idle RF refusal, early cancel, delayed cleanup and failed task allocation");
    return 0;
}
