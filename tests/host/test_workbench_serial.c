/* SPDX-License-Identifier: Apache-2.0 */
#include "device_workbench.h"
#include "driver/usb_serial_jtag.h"
#include <assert.h>
#include <string.h>

static bool installed,fail;
static const char *input;
static size_t left;
bool usb_serial_jtag_is_driver_installed(void){return installed;}
esp_err_t usb_serial_jtag_driver_install(usb_serial_jtag_driver_config_t *config){
    assert(config->rx_buffer_size>=PN_WB_LINE);
    if(fail)return ESP_FAIL;
    installed=true;return ESP_OK;
}
esp_err_t usb_serial_jtag_driver_uninstall(void){assert(installed);installed=false;return ESP_OK;}
int usb_serial_jtag_read_bytes(void *buffer,uint32_t len,unsigned wait){
    assert(installed && !wait);
    size_t n=len<left?len:left;
    if(n){memcpy(buffer,input,n);input+=n;left-=n;}
    return (int)n;
}
static void feed(pn_workbench_t *w,const char *s,size_t n,uint64_t t){
    input=s;left=n;pn_device_workbench_poll(w,t);assert(!left);
}
int main(void){
    pn_workbench_t w={0};fail=true;assert(!pn_device_workbench_open() && !installed);
    fail=false;assert(pn_device_workbench_open() && installed);
    const char *packet="PNW1\t3|12345678|2|notes\r\n";
    feed(&w,packet,3,100);assert(!w.online);
    feed(&w,packet+3,strlen(packet)-3,200);assert(w.online && w.count==1);
    char invalid[PN_WB_LINE+12];memset(invalid,'x',sizeof invalid);
    memcpy(invalid,packet,strlen(packet)-2);invalid[sizeof invalid-1]='\n';
    feed(&w,invalid,sizeof invalid,300);assert(w.seen==200);
    feed(&w,"PNW1\0noise\n",11,400);assert(w.seen==200);
    feed(&w,"PNW1\n",5,500);assert(w.count==0 && w.seen==500);
    feed(&w,packet,3,600);pn_device_workbench_close();assert(!installed);
    installed=true;assert(pn_device_workbench_open());
    feed(&w,packet+3,strlen(packet)-3,700);assert(w.seen==500);
    const char *first="PNW2 1/7\t0|00000001|0|A\t0|00000002|0|B\t1|00000003|0|C\t1|00000004|0|D\t2|00000005|0|E\t2|00000006|0|F\n";
    const char *last="PNW2 2/7\t3|00000007|0|G\n";
    const char *legacy="PNW2 legacy\nPNW1\t0|00000001|0|A\n";
    feed(&w,legacy,strlen(legacy),1000);assert(!w.count);
    feed(&w,first,strlen(first),1000);assert(!w.count);
    feed(&w,last,strlen(last),1000);assert(w.count==6 && w.total==7 && w.page==0);
    pn_wb_tick(&w,7000);assert(w.wanted_page==1);
    feed(&w,legacy,strlen(legacy),7200);assert(w.total==7 && w.wanted_page==1);
    feed(&w,first,strlen(first),7200);feed(&w,last,strlen(last),7200);
    assert(w.count==1 && w.page==1);
    pn_wb_command(&w,PN_WB_CARD,7300);
    const char *moved="PNW2 1/7\t3|00000007|4|G\t0|00000002|0|B\t1|00000003|0|C\t1|00000004|0|D\t2|00000005|0|E\t2|00000006|0|F\n";
    const char *tail="PNW2 2/7\t0|00000001|0|A\n";
    feed(&w,moved,strlen(moved),8000);feed(&w,tail,strlen(tail),8000);
    assert(w.detail && !w.turn_at && w.page==0 && w.slots[w.selected].visible_state==4);
    feed(&w,"PNW1\n",5,9000);assert(!w.count && !w.total && !w.turn_at && !w.detail);
    pn_device_workbench_close();assert(installed);
    return 0;
}
