/* SPDX-License-Identifier: Apache-2.0
 * 中文：同源升级UI只产生请求，覆盖确认、取消及忙碌导航屏障。
 * English: the shared update UI only emits requests; cover confirmation, cancellation and busy-navigation barriers. */
#include "pn_settings_ui.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static unsigned frames;
static pn_status_t present_result=PN_OK;
static pn_status_t present(void *ctx,const pn_frame_t *f,pn_refresh_t mode){
 (void)ctx;(void)mode;assert(f->width==684 && f->height==1216);frames++;
 // 可选保存真实回执帧，供灰化和等待状态视觉检查。/ Optionally save successful receipt frames for disabled/busy visual review.
 const char *prefix=getenv("PN_UPDATE_UI_CAPTURE");if(prefix && present_result==PN_OK){char path[1200];snprintf(path,sizeof path,"%s-%02u.pgm",prefix,frames);FILE *out=fopen(path,"wb");assert(out);fprintf(out,"P5\n684 1216\n255\n");for(int y=0;y<1216;y++)for(int x=0;x<684;x++)fputc(pn_frame_get(f,x,y)*17,out);assert(!fclose(out));}
 return present_result;
}
int main(void){
 pn_pool_t pool;assert(!pn_pool_init(&pool,6u*1024u*1024u,NULL,NULL,NULL));pn_settings_ui_t ui={0};
 assert(pn_settings_ui_open(&ui,&pool,NULL,NULL,present,NULL)==PN_OK);
 // V2 二层直达：点「时间、更新与关于」直接落在 Tab 0（时间与更新），并兼容 PN_SETUI_UPDATE 入口。
 // V2 2-layer direct entry: ABOUT opens Tab 0 (Time & Update) directly; PN_SETUI_UPDATE remains compatible.
 assert(pn_settings_ui_event(&ui,PN_SETUI_ABOUT,present,NULL)==PN_OK && pn_settings_ui_screen(&ui)==3 && pn_settings_ui_tab(&ui)==0);
 assert(pn_settings_ui_showing_time(&ui) && pn_settings_ui_showing_update(&ui));
 // 空闲时可切到 Tab 1（设备与存储），切回 Tab 0 仍可用；兼容 PN_SETUI_UPDATE。
 // Idle state allows switching to Tab 1 (Device & Storage) and back; PN_SETUI_UPDATE routes to Tab 0.
 assert(pn_settings_ui_hit(&ui,496,162)==PN_SETUI_ABOUT_TAB+1);
 assert(pn_settings_ui_event(&ui,PN_SETUI_ABOUT_TAB+1,present,NULL)==PN_OK && pn_settings_ui_tab(&ui)==1);
 assert(!pn_settings_ui_showing_time(&ui) && !pn_settings_ui_showing_update(&ui));
 assert(pn_settings_ui_event(&ui,PN_SETUI_UPDATE,present,NULL)==PN_OK && pn_settings_ui_screen(&ui)==3 && pn_settings_ui_tab(&ui)==0);
 assert(pn_settings_ui_hit(&ui,300,914)==-1 && pn_settings_ui_event(&ui,PN_SETUI_UPDATE_REBOOT,present,NULL)==PN_EMPTY);
 pn_settings_update_t state={.available=true};pn_settings_ui_set_update(&ui,&state);assert(pn_settings_ui_present(&ui,present,NULL)==PN_OK);
 assert(pn_settings_ui_hit(&ui,300,914)==PN_SETUI_UPDATE_CHECK);
 assert(pn_settings_ui_event(&ui,PN_SETUI_UPDATE_CHECK,present,NULL)==PN_OK && ui.request==PN_SETUI_UPDATE_CHECK);ui.request=0;
 // OTA 进行中：主按钮禁用、显示取消更新、禁用 Tab 1 且阻止返回/切首页。
 // OTA running: primary button disabled, cancel visible, Tab 1 disabled, Back/Home blocked.
 state.running=true;pn_settings_ui_set_update(&ui,&state);assert(pn_settings_ui_present(&ui,present,NULL)==PN_OK);
 assert(pn_settings_ui_hit(&ui,300,914)==-1 && pn_settings_ui_hit(&ui,300,1006)==PN_SETUI_UPDATE_CANCEL);
 assert(pn_settings_ui_hit(&ui,496,162)==-1 && pn_settings_ui_event(&ui,PN_SETUI_ABOUT_TAB+1,present,NULL)==PN_BUSY);
 assert(pn_settings_ui_event(&ui,PN_SETUI_BACK,present,NULL)==PN_BUSY && ui.request==PN_SETUI_UPDATE_CANCEL && pn_settings_ui_screen(&ui)==3);ui.request=0;
 assert(pn_settings_ui_event(&ui,PN_SETUI_HOME,present,NULL)==PN_BUSY && !ui.request);
 // 结束快照被取消后保留未呈现标记；重试必须显示最新可检查状态。 / A cancelled terminal draw retains the unpresented marker; retry presents the latest checkable state.
 state.running=false;pn_settings_ui_set_update(&ui,&state);present_result=PN_CANCELLED;
 assert(pn_settings_ui_present(&ui,present,NULL)==PN_CANCELLED && !ui.presented);
 present_result=PN_OK;assert(pn_settings_ui_present(&ui,present,NULL)==PN_OK && ui.presented && pn_settings_ui_hit(&ui,300,914)==PN_SETUI_UPDATE_CHECK);
 // 待安装阶段同样锁定 Tab 1 与返回，且允许点击安装或取消更新。
 // Install confirmation stage also locks Tab 1 & Back while allowing install or cancel.
 state.running=false;state.install=true;pn_settings_ui_set_update(&ui,&state);assert(pn_settings_ui_present(&ui,present,NULL)==PN_OK);
 assert(pn_settings_ui_hit(&ui,300,914)==PN_SETUI_UPDATE_INSTALL && pn_settings_ui_hit(&ui,300,1006)==PN_SETUI_UPDATE_CANCEL);
 assert(pn_settings_ui_hit(&ui,496,162)==-1 && pn_settings_ui_event(&ui,PN_SETUI_ABOUT_TAB+1,present,NULL)==PN_BUSY);
 assert(pn_settings_ui_event(&ui,PN_SETUI_BACK,present,NULL)==PN_BUSY && ui.request==PN_SETUI_UPDATE_CANCEL);ui.request=0;
 assert(pn_settings_ui_event(&ui,PN_SETUI_UPDATE_REBOOT,present,NULL)==PN_EMPTY);
 // 待重启阶段锁定 Tab 1 与返回，点击主按钮发出重启请求。
 // Reboot confirmation stage locks Tab 1 & Back and emits reboot on primary action.
 state.install=false;state.reboot=true;pn_settings_ui_set_update(&ui,&state);assert(pn_settings_ui_present(&ui,present,NULL)==PN_OK);
 assert(pn_settings_ui_hit(&ui,300,914)==PN_SETUI_UPDATE_REBOOT && pn_settings_ui_hit(&ui,496,162)==-1);
 assert(pn_settings_ui_event(&ui,PN_SETUI_ABOUT_TAB+1,present,NULL)==PN_BUSY);
 assert(pn_settings_ui_event(&ui,PN_SETUI_UPDATE_REBOOT,present,NULL)==PN_OK && ui.request==PN_SETUI_UPDATE_REBOOT);
 pn_settings_ui_close(&ui);assert(!pool.used && !pool.live && frames>=9);puts("OTA shared UI: unavailable/check/busy/install/restart, tab-lock, explicit requests and navigation cancellation passed");return 0;
}
