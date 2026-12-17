/*
 * SPDX-License-Identifier: Apache-2.0
 * 中文：中文传输状态与阅读菜单绘制，未知数据字形使用边框回退。
 * English: Chinese transfer status and reading-menu painting with boxed fallback for unknown data glyphs.
 * 冻结：只绘制，不改变阅读位置、设置、网络或电源。
 * Frozen: paint only, never change reading positions, settings, networks or power.
 */
#include "pn_transfer_view.h"
#include "pn_widgets.h"
#include <stdio.h>
#include "pn_qr.h"
#include <string.h>
static pn_status_t text(pn_font_t *font,pn_frame_t *frame,const char *s,int x,int y){return pn_w_text(font,frame,s,x,y,frame->width-32-x,PN_ALIGN_LEFT);}
static pn_status_t button(pn_font_t *font,pn_frame_t *frame,const char *label,int y){return pn_w_button(font,frame,label,32,y,frame->width-64,100,0u);}
static bool valid(pn_font_t *font,pn_frame_t *frame){
    if(!font || !font->impl || !frame || !frame->pixels)return false;
    return (frame->width==684 && frame->height==1216 && frame->stride>=342)
        || (frame->width==1216 && frame->height==684 && frame->stride>=608);
}
/* 五槽菜单：继续/书架/热点/局域网（可选）/设置。/ Five-slot menu: resume/shelf/hotspot/LAN (optional)/settings. */
pn_status_t pn_reading_menu_render_lan(bool resume,const char *lan,pn_font_t *font,pn_frame_t *frame){
 if(!valid(font,frame))return PN_INVALID;
 pn_frame_clear(frame,15);pn_status_t s=pn_w_header(font,frame,"","阅读与传输",NULL);
 if(frame->width==1216 && frame->height==684){
  if(s==PN_OK)s=pn_w_button(font,frame,resume?"继续阅读":"返回",32,176,564,96,PN_W_SELECTED);
  if(s==PN_OK)s=pn_w_button(font,frame,"全部书库",620,176,564,96,0u);
  if(s==PN_OK)s=pn_w_button(font,frame,"热点传书",32,296,564,96,0u);
  if(s==PN_OK && lan){char label[96];snprintf(label,sizeof label,"局域网传书：%s",lan);s=pn_w_button(font,frame,label,620,296,564,96,0u);}
  if(s==PN_OK)s=pn_w_button(font,frame,"设置（壁纸、字体、翻页）",32,416,564,96,0u);
  if(s==PN_OK)s=text(font,frame,"进入前保存位置，退出后回到原书",32,576);
  return s;
 }
 if(s==PN_OK)s=button(font,frame,resume?"继续阅读":"返回",230);
 if(s==PN_OK)s=button(font,frame,"全部书库",370);
 if(s==PN_OK)s=button(font,frame,"热点传书",510);
 if(s==PN_OK && lan){char label[96];snprintf(label,sizeof label,"局域网传书：%s",lan);s=button(font,frame,label,650);}
 if(s==PN_OK)s=button(font,frame,"设置（壁纸、字体、翻页）",790);
 if(s==PN_OK)s=text(font,frame,"进入前保存位置，退出后回到原书",32,1110);
 return s;
}
int pn_reading_menu_hit_lan(int x,int y,bool lan){
 if(pn_ui_landscape()){
  if(y>=176 && y<272){if(x>=32 && x<596)return PN_READING_MENU_RESUME;if(x>=620 && x<1184)return PN_READING_MENU_SHELF;}
  if(y>=296 && y<392){if(x>=32 && x<596)return PN_READING_MENU_TRANSFER;if(lan && x>=620 && x<1184)return PN_READING_MENU_LAN;}
  if(y>=416 && y<512 && x>=32 && x<596)return PN_READING_MENU_SETTINGS;
  return -1;
 }
 if(x<32 || x>=652 || y<230 || (y-230)%140>=100)return -1;
 const int slots[]={PN_READING_MENU_RESUME,PN_READING_MENU_SHELF,PN_READING_MENU_TRANSFER,PN_READING_MENU_LAN,PN_READING_MENU_SETTINGS};
 int row=(y-230)/140;if(row>=5)return -1;
 return slots[row]==PN_READING_MENU_LAN && !lan?-1:slots[row];
}
pn_status_t pn_reading_menu_render(bool resume,pn_font_t *font,pn_frame_t *frame){return pn_reading_menu_render_lan(resume,NULL,font,frame);}
int pn_reading_menu_hit(int x,int y){return pn_reading_menu_hit_lan(x,y,false);}
static void failure_detail(const pn_transfer_view_t *v,char *detail,size_t cap){
   const char *const stages[]={"存储检查","文件任务","无线启动","网络连接","接收服务"};
   if(v->station && v->failed_stage==3 && v->disconnect_reason)
       snprintf(detail,cap,"无线连接断开，原因码 %u",v->disconnect_reason);
   else if(v->station && v->timed_out)snprintf(detail,cap,"连接超时，请检查信号和路由器");
   else if(v->native_error>0)snprintf(detail,cap,"%s：%d / 0x%X",stages[v->failed_stage<5?v->failed_stage:0],v->error,(unsigned)v->native_error);
   else snprintf(detail,cap,"%s失败，错误码 %d",stages[v->failed_stage<5?v->failed_stage:0],v->error);
}
pn_status_t pn_transfer_view_render(const pn_transfer_view_t *v,pn_font_t *font,pn_frame_t *frame){
 if(!v || !valid(font,frame) || !memchr(v->ssid,0,sizeof v->ssid) || !memchr(v->password,0,sizeof v->password) || !memchr(v->address,0,sizeof v->address))return PN_INVALID;
 pn_frame_clear(frame,15);pn_status_t s=pn_w_header(font,frame,"",v->station?"局域网传书":"热点传书",NULL);
 if(frame->width==1216 && frame->height==684){
  // 横屏双栏传输页：左二维码，右连接信息与停止按钮。/ Landscape 2-column transfer view: QR left, info & stop button right.
  if(v->phase==PN_TVIEW_READY && v->station){
   if(s==PN_OK)s=pn_w_text(font,frame,"扫码打开网页",32,190,564,PN_ALIGN_CENTER);
   if(s==PN_OK)s=pn_qr_draw(v->address,frame,174,210,280);
   if(s==PN_OK)s=pn_w_text(font,frame,"手机连接同一 Wi-Fi 后扫码即可传书",32,538,564,PN_ALIGN_CENTER);
   const char *labels[]={"网络名称",v->ssid,"网页地址",v->address};
   for(unsigned i=0;i<4 && s==PN_OK;i++)s=pn_w_text(font,frame,labels[i],i%2?796:644,230+(int)(i/2)*72,i%2?388:144,PN_ALIGN_LEFT);
   if(s==PN_OK)s=pn_w_text(font,frame,v->busy?"正在接收或校验文件，请勿拔卡":"已连接，等待网页发送",644,412,540,PN_ALIGN_LEFT);
   if(s==PN_OK)s=pn_w_button(font,frame,"停止传输并返回",644,552,540,88,0u);
   return s;
  }
  if(v->phase==PN_TVIEW_READY){
   char payload[256];
   if(s==PN_OK)s=pn_w_text(font,frame,"扫码连接热点",32,190,264,PN_ALIGN_CENTER);
   if(s==PN_OK)s=pn_w_text(font,frame,"扫码打开网页",328,190,264,PN_ALIGN_CENTER);
   if(s==PN_OK)s=pn_qr_wifi_payload(v->ssid,v->password,payload,sizeof payload);
   if(s==PN_OK)s=pn_qr_draw(payload,frame,32,210,264);
   if(s==PN_OK)s=pn_qr_draw(v->address,frame,328,210,264);
   if(s==PN_OK)s=pn_w_text(font,frame,"先连热点，再打开网页即可传书",32,526,560,PN_ALIGN_CENTER);
   const char *labels[]={"热点名称",v->ssid,"热点口令",v->password,"网页地址",v->address};
   for(unsigned i=0;i<6 && s==PN_OK;i++)s=pn_w_text(font,frame,labels[i],i%2?796:644,218+(int)(i/2)*66,i%2?388:144,PN_ALIGN_LEFT);
   if(s==PN_OK)s=pn_w_text(font,frame,v->busy?"正在接收或校验文件，请勿拔卡":"已连接，等待网页发送",644,442,540,PN_ALIGN_LEFT);
   if(s==PN_OK)s=pn_w_button(font,frame,"停止传输并返回",644,552,540,88,0u);
   return s;
  }
  if(v->phase==PN_TVIEW_STARTING){if(s==PN_OK)s=pn_w_wait_status(font,frame,v->station?"正在连接网络":"正在开启传输","请稍候，阅读位置已保存",-1,170);}
  else if(v->phase==PN_TVIEW_STOPPING){if(s==PN_OK)s=pn_w_wait_status(font,frame,"正在关闭传输","等待文件处理结束，请勿拔卡",-1,170);}
  else{
   if(s==PN_OK)s=text(font,frame,v->station?"无法连接已保存网络，可改用热点传书":"传输未能继续",32,230);
   if(s==PN_OK)s=text(font,frame,v->released?"资源已关闭，可返回阅读":"尚未归还存储，请重试关闭",32,306);
   char detail[128];failure_detail(v,detail,sizeof detail);
   if(s==PN_OK)s=text(font,frame,detail,32,382);
  }
  if(s==PN_OK && v->phase!=PN_TVIEW_STOPPING)s=pn_w_button(font,frame,v->phase==PN_TVIEW_FAILED?(v->released?"返回阅读":"重试关闭"):"停止传输并返回",348,552,520,88,0u);
  return s;
 }
 if(v->phase==PN_TVIEW_READY && v->station){
  // 局域网：手机已在同一网络，只给网页码。/ LAN: the phone is already on the same network, so only the web-page code is shown.
  if(s==PN_OK)s=text(font,frame,"扫码打开网页",200,212);
  if(s==PN_OK)s=pn_qr_draw(v->address,frame,202,232,280);
  if(s==PN_OK)s=text(font,frame,"手机连接同一WiFi后扫码即可传书",32,566);
  const char *labels[]={"网络名称",v->ssid,"网页地址",v->address};
  for(unsigned i=0;i<4 && s==PN_OK;i++)s=text(font,frame,labels[i],i%2?220:32,636+(int)(i/2)*80);
  if(s==PN_OK)s=text(font,frame,v->busy?"正在接收或校验文件":"已连接，等待网页发送",32,1010);
 }else if(v->phase==PN_TVIEW_READY){
  char payload[256];
  if(s==PN_OK)s=text(font,frame,"扫码连接热点",32,212);
  if(s==PN_OK)s=text(font,frame,"扫码打开网页",364,212);
  if(s==PN_OK)s=pn_qr_wifi_payload(v->ssid,v->password,payload,sizeof payload);
  if(s==PN_OK)s=pn_qr_draw(payload,frame,32,232,280);
  if(s==PN_OK)s=pn_qr_draw(v->address,frame,364,232,280);
  if(s==PN_OK)s=text(font,frame,"先连热点，再打开网页即可传书",32,566);
  const char *labels[]={"热点名称",v->ssid,"热点口令",v->password,"网页地址",v->address};
  for(unsigned i=0;i<6 && s==PN_OK;i++)s=text(font,frame,labels[i],i%2?220:32,636+(int)(i/2)*80);
  if(s==PN_OK)s=text(font,frame,v->busy?"正在接收或校验文件":"已连接，等待网页发送",32,1010);
 }else if(v->phase==PN_TVIEW_STARTING){if(s==PN_OK)s=pn_w_wait_status(font,frame,v->station?"正在连接网络":"正在开启传输","请稍候，阅读位置已保存",-1,300);}
 else if(v->phase==PN_TVIEW_STOPPING){if(s==PN_OK)s=pn_w_wait_status(font,frame,"正在关闭传输","等待文件处理结束，请勿拔卡",-1,300);}
 else{if(s==PN_OK)s=text(font,frame,v->station?"无法连接已保存网络，可改用热点传书":"传输未能继续",32,330);if(s==PN_OK)s=text(font,frame,v->released?"资源已关闭，可返回阅读":"尚未归还存储，请重试关闭",32,420);
  char detail[128];failure_detail(v,detail,sizeof detail);
   if(s==PN_OK)s=text(font,frame,detail,32,510);}
 if(s==PN_OK && v->phase==PN_TVIEW_READY && v->busy)s=pn_w_wait_status(font,frame,"正在接收或校验文件","请等待保存完成，勿拔出存储卡",-1,724);
 if(s==PN_OK && v->phase!=PN_TVIEW_STOPPING)s=button(font,frame,v->phase==PN_TVIEW_FAILED?(v->released?"返回阅读":"重试关闭"):"停止传输并返回",1070);
 return s;
}
int pn_transfer_view_hit(const pn_transfer_view_t *v,int x,int y){
 if(!v || v->phase==PN_TVIEW_STOPPING)return -1;
 if(pn_ui_landscape()){
  if(v->phase==PN_TVIEW_READY)return x>=644 && x<1184 && y>=552 && y<640?PN_TRANSFER_VIEW_STOP:-1;
  return x>=348 && x<868 && y>=552 && y<640?PN_TRANSFER_VIEW_STOP:-1;
 }
 return x>=32 && x<652 && y>=1070 && y<1170?PN_TRANSFER_VIEW_STOP:-1;
}
