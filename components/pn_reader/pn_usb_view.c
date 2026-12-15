/* SPDX-License-Identifier: Apache-2.0
 * 中文：USB直接复制说明与结束入口，渲染无硬件副作用。
 * English: USB direct-copy directions and exit entry with no rendering hardware side effects. */
#include "pn_usb_view.h"
#include "pn_orientation.h"
#include "pn_sd_layout.h"
#include "pn_widgets.h"
pn_status_t pn_usb_view_render(const pn_usb_view_t *v,pn_font_t *font,pn_frame_t *f){
    if(!v || !font || !font->impl || !f || !f->pixels)return PN_INVALID;
    bool land=(f->width==1216 && f->height==684);
    if(!land && (f->width!=684 || f->height!=1216))return PN_INVALID;
    int size=font->pixels;pn_frame_clear(f,15);
    int fw=f->width,cw=fw-64,btn_y=land?564:1030,btn_h=land?84:100;
    pn_status_t s=pn_w_header(font,f,"","USB 传输",NULL);
    if(!v->failed && (v->starting || v->stopping)){
        if(s==PN_OK)s=pn_w_wait_status(font,f,v->stopping?"正在结束 USB 传输":"正在准备 USB 传输","正在交接存储卡，请稍候",-1,-1);
        if(s==PN_OK)s=pn_font_size(font,32);
        if(s==PN_OK)s=pn_w_button(font,f,v->stopping?"正在恢复存储卡":"结束 USB 传输",32,btn_y,cw,btn_h,v->stopping?PN_W_DISABLED:0);
        pn_status_t restored=pn_font_size(font,size);return s==PN_OK?restored:s;
    }
    const char *state=v->failed?"USB 操作失败，请结束重试":v->stopping?"正在停止并恢复存储卡":v->starting?"正在准备存储卡":v->released?"USB 已结束":v->connected?"电脑已连接":"等待电脑连接";
    const char *paths[]={"图书  /" PN_SD_BOOKS,"字体  /" PN_SD_FONTS,"封面  /" PN_SD_COVERS,"横幅  /" PN_SD_BANNERS,"锁屏  /" PN_SD_WALLPAPERS,"遮罩  /" PN_SD_MASKS,"背景  /" PN_SD_BACKGROUNDS,"词典  /" PN_SD_DICTS};
    if(land){
        if(s==PN_OK)s=pn_font_size(font,32);
        if(s==PN_OK)s=pn_w_text_lines_ex(font,f,state,32,172,540,2,42,0,true);
        if(s==PN_OK)s=pn_font_size(font,24);
        if(s==PN_OK)s=pn_w_text_lines_ex(font,f,"使用数据线连接电脑，在磁盘中按右侧目录复制。传输期间暂停阅读与无线连接。",32,268,540,3,36,4,false);
        if(s==PN_OK)s=pn_w_text_lines_ex(font,f,"电脑直接读写不经过网页上传校验。复制完成后先安全弹出，再点击下方按钮结束。",32,412,540,3,36,4,false);
        pn_w_round_fill(f,608,144,576,388,16,PN_UI_SURFACE);
        pn_w_round_stroke(f,608,144,576,388,16,1.0f,11);
        for(unsigned i=0;i<8 && s==PN_OK;i++)s=pn_w_text_ex(font,f,paths[i],636,192+(int)i*42,520,PN_ALIGN_LEFT,0,false);
    }else{
        if(s==PN_OK)s=pn_font_size(font,32);
        if(s==PN_OK)s=pn_w_text_lines_ex(font,f,state,32,260,620,2,44,0,true);
        if(s==PN_OK)s=pn_font_size(font,24);
        if(s==PN_OK)s=pn_w_text_lines_ex(font,f,"使用数据线连接电脑，在磁盘中按以下目录复制。传输期间暂停阅读与无线连接。",32,390,620,3,36,4,false);
        for(unsigned i=0;i<8 && s==PN_OK;i++)s=pn_w_text_ex(font,f,paths[i],32,498+(int)i*36,620,PN_ALIGN_LEFT,0,false);
        if(s==PN_OK)s=pn_w_text_lines_ex(font,f,"这是电脑直接读写，文件不经过网页上传校验。复制完成后先在电脑安全弹出，再点击结束。",32,810,620,3,36,4,false);
    }
    if(s==PN_OK)s=pn_w_button(font,f,v->failed?"重试结束":v->released?"返回传书":"结束 USB 传输",32,btn_y,cw,btn_h,0);
    pn_status_t restored=pn_font_size(font,size);return s==PN_OK?restored:s;
}
int pn_usb_view_hit(int x,int y){
    if(pn_ui_landscape())return x>=32 && x<1184 && y>=564 && y<648?PN_USB_VIEW_STOP:-1;
    return x>=32 && x<652 && y>=1030 && y<1130?PN_USB_VIEW_STOP:-1;
}
