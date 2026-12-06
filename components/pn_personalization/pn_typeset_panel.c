/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_typeset_panel.h"
#include "pn_layout_picker.h"
#include "pn_builtin_art.h"
#include "pn_settings_ui.h"
#include "pn_widgets.h"
#include <stdio.h>
#include <string.h>

static void preview_column_guide(pn_frame_t *frame,const pn_style_t *style,int x,int left,int top,int bottom,int start,int end,int px,int pitch){
    if(!style || !style->reading_line || start>=end)return;
    bool follow=style->reading_line_follow!=0;
    int from=follow?start:top,to=follow?end:bottom;
    int pos=x-(follow?(px+11)/12:(pitch>px?(pitch-px)/2:0))-style->reading_line_offset;
    if(pos<left || pos>=x+px)return;
    pn_typeset_preview_guide_axis(frame,true,style->reading_line,style->reading_line_shade,from,to-from,pos,pn_style_guide_thickness(style),style->reading_line_dash,style->reading_line_gap,px,follow);
}
pn_status_t pn_typeset_preview_columns(pn_font_t *font,pn_frame_t *frame,const char *text,int left,int top,int right,int bottom,int pitch,int step,int indent,const pn_style_t *style){
    int px=font->pixels,x=right-px,y=top+indent;
    if(y+px>bottom)y=top;
    int start=y,end=y;
    while(*text && x>=left){
        if(*text=='\n' || y+px>bottom){
            preview_column_guide(frame,style,x,left,top,bottom,start,end,px,pitch);
            bool paragraph=*text=='\n';if(paragraph)text++;
            x-=pitch+(paragraph && style?px*style->gap_percent/100:0);y=top+(paragraph?indent:0);start=end=y;continue;
        }
        size_t n=1;while(n<4 && ((unsigned char)text[n]&0xc0)==0x80)n++;
        char glyph[5]={0};memcpy(glyph,text,n);text+=n;
        pn_status_t s=pn_w_text_ex(font,frame,glyph,x,y+px*7/8,px+2,PN_ALIGN_CENTER,0,false);
        if(s!=PN_OK)return s;
        end=y+px;y+=step;
    }
    if(x>=left)preview_column_guide(frame,style,x,left,top,bottom,start,end,px,pitch);
    return PN_OK;
}

int pn_margin_step_mult(uint8_t m){return (m==5u || m==10u)?(int)m:1;}
pn_status_t pn_margin_step_bar(pn_font_t *font,pn_frame_t *frame,int y,int base,uint8_t mult_raw){
    int mult=pn_margin_step_mult(mult_raw);
    char lbl[32];snprintf(lbl,sizeof lbl,"步进 %d px",base*mult);
    pn_status_t s=pn_font_size(font,24);
    if(s==PN_OK)s=pn_w_text_ex(font,frame,lbl,32,y+38,240,PN_ALIGN_LEFT,mult>1?PN_UI_INK:PN_UI_MUTED,mult>1);
    static const char *const ml[3]={"×1","×5","×10"};
    static const int mv[3]={1,5,10};
    pn_w_round_stroke(frame,292,y,360,58,12,1.5f,PN_UI_INK);
    if(s==PN_OK)s=pn_font_size(font,24);
    for(int i=0;i<3 && s==PN_OK;i++){
        int cx=292+i*120;bool sel=(mult==mv[i]);
        if(sel)pn_w_round_fill(frame,cx+3,y+3,114,52,9,PN_UI_INK);
        s=pn_w_text_ex(font,frame,ml[i],cx+4,y+38,112,PN_ALIGN_CENTER,sel?PN_UI_PAPER:PN_UI_INK,sel);
        if(i<2 && !sel && mult!=mv[i+1])pn_frame_rect(frame,cx+120,y+12,1,34,11);
    }
    return s;
}
uint8_t pn_margin_step_select(uint8_t current,unsigned choice){
    static const uint8_t scales[]={1,5,10};
    uint8_t next=scales[choice];
    return current==next?1:next;
}
void pn_typeset_preview_guide_axis(pn_frame_t *frame,bool vertical,unsigned style,unsigned shade,int x0,int width,int y,int thickness,uint8_t custom_dash,uint8_t custom_gap,int font_pixels,bool follow){
    if(!frame || !frame->pixels || style<1u || style>3u || width<=0 || y<0 || y>=(vertical?frame->width:frame->height))return;
    int h=thickness<1?1:(thickness>3?3:thickness);
    int limit=vertical?frame->width:frame->height;
    if(y+h>limit)h=limit-y;
    if(h<=0)return;
    static const uint8_t inks[4]={10,7,4,0};
    uint8_t ink=inks[shade<4?shade:0];
    if(style==3u){if(vertical)pn_frame_rect(frame,y,x0,h,width,ink);else pn_frame_rect(frame,x0,y,width,h,ink);return;}
    int dash=style==1?19:2,gap=style==1?12:11;
    if(follow){
        int px=(font_pixels>=20 && font_pixels<=PN_STYLE_BODY_MAX_PIXELS)?font_pixels:44;
        if(style==1){dash=px*19/44;if(dash<10)dash=10;if(dash>32)dash=32;gap=px*12/44;if(gap<6)gap=6;if(gap>20)gap=20;}
        else{dash=h+1;if(dash>4)dash=4;gap=px*11/44;if(gap<6)gap=6;if(gap>20)gap=20;}
    }
    if(custom_dash>=4u && custom_dash<=40u)dash=(int)custom_dash;
    if(custom_gap>=4u && custom_gap<=40u)gap=(int)custom_gap;
    int period=dash+gap;if(period<2)period=2;
    for(int x=0;x<width;x+=period){int w=width-x;if(w>dash)w=dash;if(vertical)pn_frame_rect(frame,y,x0+x,h,w,ink);else pn_frame_rect(frame,x0+x,y,w,h,ink);}
}
void pn_typeset_preview_guide(pn_frame_t *frame,unsigned style,unsigned shade,int x0,int width,int y,int thickness,uint8_t custom_dash,uint8_t custom_gap,int font_pixels,bool follow){
    pn_typeset_preview_guide_axis(frame,false,style,shade,x0,width,y,thickness,custom_dash,custom_gap,font_pixels,follow);
}
enum {
    /* 顶部预览卡片 / Top live preview card */
    PREVIEW_X = 32,
    PREVIEW_Y = 138,
    PREVIEW_W = 620,
    PREVIEW_H = 170,
    PREVIEW_HEADER_Y = 180,

    /* 快捷预设与命名方案 / Presets and named profiles bar */
    PRESET_Y = 322,
    PRESET_H = 56,

    /* 分类页签（基础排版 / 样式与显示）/ Category tab bar */
    TAB_X = 32,
    TAB_Y = 394,
    TAB_W = 620,
    TAB_H = 54,
    TAB_HALF_W = 310,

    /* 分页 0：阅读方向独立卡片 / Tab 0: dedicated reading direction card */
    DIR_X = 32,
    DIR_Y = 462,
    DIR_W = 620,
    DIR_H = 76,
    DIR_SEG_X = 376,
    DIR_SEG_Y = 474,
    DIR_SEG_W = 264,
    DIR_SEG_H = 52,
    DIR_SEG_MID = 508,

    /* 分页 0：2×4 基础步进卡片网格 / Tab 0: 2x4 core stepper grid */
    STEP_GRID_X = 32,
    STEP_GRID_Y = 554,
    STEP_COL_PITCH = 320,
    STEP_ROW_PITCH = 136,
    STEP_CELL_W = 300,
    STEP_CELL_H = 120,
    STEP_BTN_Y_OFF = 46,
    STEP_BTN_W = 74,
    STEP_BTN_H = 62,
    STEP_HIT_TOP_OFF = 42,
    STEP_HIT_SIDE_W = 92,
    STEP_DETAIL_X_OFF = 188,
    STEP_DETAIL_Y_OFF = 8,
    STEP_DETAIL_W = 100,
    STEP_DETAIL_H = 30,
    STEP_DETAIL_HIT_X = 180,

    /* 分页 1：两组 2×2 样式与显示卡片 / Tab 1: two grouped 2x2 sections */
    STYLE_GROUP0_Y = 490,
    STYLE_ROW0_Y = 504,
    STYLE_ROW1_Y = 636,
    STYLE_GROUP1_Y = 794,
    STYLE_ROW2_Y = 808,
    STYLE_ROW3_Y = 940,
    STYLE_CELL_W = 300,
    STYLE_CELL_H = 116,

    GSTYLE_FIELD_COUNT = 8
};

/// 基础排版页的八个步进控件（2×4 网格，绘制和命中共用）。/ Eight steppers on the basic tab (2x4 grid, shared by drawing and hit testing).
static const struct {
    const char *label; ///< 设置名称 / Setting label
    int command; ///< 减少命令，加一为增加 / Decrement command; plus one increments
} stepper_cells[GSTYLE_FIELD_COUNT]={
    {"字号",PN_SETUI_GSTYLE_ADJ},        {"行距",PN_SETUI_GSTYLE_ADJ+2},
    {"段距",PN_SETUI_GSTYLE_ADJ+4},      {"边距",PN_SETUI_GSTYLE_ADJ+6},
    {"首行缩进",PN_SETUI_GSTYLE_ADJ+8},  {"字间距",PN_SETUI_GSTYLE_ADJ+10},
    {"字重",PN_SETUI_GSTYLE_ADJ+12},     {"清晰度",PN_SETUI_GSTYLE_ADJ+14}
};

/// 样式与显示页的八张分组卡片（上组字体与装饰，下组阅读辅助与栏位）。/ Eight grouped cards on the style tab (top: fonts & styling, bottom: guides & chrome).
static const struct {
    const char *label; ///< 卡片标题 / Card title
    int command; ///< 触发命令 / Dispatched command
    bool toggle; ///< 右侧开关型卡片 / Trailing toggle-switch card
} style_cells[8]={
    {"正文字体",PN_SETUI_GSTYLE_FONTS,false},   {"背景",PN_SETUI_GSTYLE_BG,false},
    {"章节标题",PN_SETUI_GSTYLE_CHAPTER,false}, {"引号格式",PN_SETUI_GSTYLE_QUOTE,false},
    {"阅读线微调",PN_SETUI_GSTYLE_GUIDE,false}, {"状态栏设置",PN_SETUI_STATUS_BAR,false},
    {"上下栏",PN_SETUI_GSTYLE_BARS,true},       {"书内图片",PN_SETUI_GSTYLE_IMAGES,true}
};

/// 返回样式与显示页第 row（0..3）行的顶部坐标。/ Return the top Y coordinate for row 0..3 on the style tab.
static int style_row_top(unsigned row){
    static const int tops[4]={STYLE_ROW0_Y,STYLE_ROW1_Y,STYLE_ROW2_Y,STYLE_ROW3_Y};
    return tops[row<4u?row:3u];
}

/// 绘制分类页签栏（基础排版 / 样式与显示）。/ Draw the category tab bar (Basic / Style & Display).
static pn_status_t draw_tab_bar(pn_font_t *font,pn_frame_t *f,unsigned tab){
    static const char *const titles[PN_TYPESET_TAB_COUNT]={"基础排版","样式与显示"};
    pn_frame_rect(f,TAB_X,TAB_Y+TAB_H-2,TAB_W,2,PN_UI_SELECT);
    pn_status_t s=pn_font_size(font,26);
    for(unsigned i=0;i<PN_TYPESET_TAB_COUNT && s==PN_OK;i++){
        int tx=TAB_X+(int)i*TAB_HALF_W;
        bool active=(i==tab);
        s=pn_w_text_ex(font,f,titles[i],tx+8,TAB_Y+36,TAB_HALF_W-16,PN_ALIGN_CENTER,active?PN_UI_INK:5,active);
        if(active)pn_frame_rect(f,tx+45,TAB_Y+TAB_H-4,TAB_HALF_W-90,4,PN_UI_INK);
    }
    return s;
}

/// 绘制独立阅读方向卡片（左标题，右横排/竖排二选一分段）。/ Draw the dedicated reading-direction card with left label and right segmented toggle.
static pn_status_t draw_direction_card(pn_font_t *font,pn_frame_t *f,bool vertical){
    pn_w_round_fill(f,DIR_X+2,DIR_Y+2,DIR_W-4,DIR_H,14,PN_UI_SELECT);
    pn_w_round_fill(f,DIR_X,DIR_Y,DIR_W,DIR_H,14,PN_UI_PAPER);
    pn_w_round_stroke(f,DIR_X,DIR_Y,DIR_W,DIR_H,14,1.5f,9);
    pn_status_t s=pn_font_size(font,26);
    if(s==PN_OK)s=pn_w_text_ex(font,f,"阅读方向",DIR_X+18,DIR_Y+47,280,PN_ALIGN_LEFT,PN_UI_INK,true);
    pn_w_round_fill(f,DIR_SEG_X,DIR_SEG_Y,DIR_SEG_W,DIR_SEG_H,12,PN_UI_SURFACE);
    pn_w_round_stroke(f,DIR_SEG_X,DIR_SEG_Y,DIR_SEG_W,DIR_SEG_H,12,1.5f,10);
    static const char *const opts[2]={"横排","竖排"};
    if(s==PN_OK)s=pn_font_size(font,24);
    for(unsigned i=0;i<2 && s==PN_OK;i++){
        int sx=DIR_SEG_X+3+(int)i*130,sw=128;
        bool active=(i==1)==vertical;
        if(active)pn_w_round_fill(f,sx,DIR_SEG_Y+3,sw,DIR_SEG_H-6,9,PN_UI_INK);
        s=pn_w_text_ex(font,f,opts[i],sx+4,DIR_SEG_Y+35,sw-8,PN_ALIGN_CENTER,active?PN_UI_PAPER:4,active);
    }
    return s;
}

/// 绘制宽裕型双列步进卡片：上方标题（边距带独立「详调 >」胶囊），下方居中大按钮与数值。
/// Draw a spacious two-column stepper card: top label (plus a dedicated "Details >" pill on Margins), centered large buttons and value below.
static pn_status_t draw_stepper_cell(pn_font_t *font,pn_frame_t *f,unsigned index,const char *value,int x,int y,bool selected){
    const char *label=stepper_cells[index].label;
    pn_w_round_fill(f,x+2,y+2,STEP_CELL_W-4,STEP_CELL_H,14,PN_UI_SELECT);
    pn_w_round_fill(f,x,y,STEP_CELL_W,STEP_CELL_H,14,PN_UI_PAPER);
    pn_w_round_stroke(f,x,y,STEP_CELL_W,STEP_CELL_H,14,selected?2.5f:1.5f,selected?PN_UI_INK:9);
    pn_status_t s=pn_font_size(font,22);
    if(s==PN_OK)s=pn_w_text_ex(font,f,label,x+16,y+32,index==3?172:268,PN_ALIGN_LEFT,4,false);
    if(index==3 && s==PN_OK){
        int dx=x+STEP_DETAIL_X_OFF,dy=y+STEP_DETAIL_Y_OFF;
        pn_w_round_fill(f,dx,dy,STEP_DETAIL_W,STEP_DETAIL_H,8,PN_UI_SURFACE);
        pn_w_round_stroke(f,dx,dy,STEP_DETAIL_W,STEP_DETAIL_H,8,1.0f,10);
        s=pn_font_size(font,18);
        if(s==PN_OK)s=pn_w_text_ex(font,f,"详调 >",dx+4,dy+21,STEP_DETAIL_W-8,PN_ALIGN_CENTER,PN_UI_INK,true);
    }
    bool choice=index==3 || index==6 || index==7;
    int by=y+STEP_BTN_Y_OFF,lx=x+10,rx=x+STEP_CELL_W-10-STEP_BTN_W;
    pn_w_round_fill(f,lx,by,STEP_BTN_W,STEP_BTN_H,10,PN_UI_SURFACE);
    pn_w_round_stroke(f,lx,by,STEP_BTN_W,STEP_BTN_H,10,1.5f,8);
    pn_w_round_fill(f,rx,by,STEP_BTN_W,STEP_BTN_H,10,PN_UI_SURFACE);
    pn_w_round_stroke(f,rx,by,STEP_BTN_W,STEP_BTN_H,10,1.5f,8);
    pn_w_icon(f,choice?PN_ICON_BACK:PN_ICON_MINUS,lx+(STEP_BTN_W-24)/2,by+(STEP_BTN_H-24)/2,24,PN_UI_INK);
    pn_w_icon(f,choice?PN_ICON_CHEVRON:PN_ICON_PLUS,rx+(STEP_BTN_W-24)/2,by+(STEP_BTN_H-24)/2,24,PN_UI_INK);
    if(s==PN_OK)s=pn_font_size(font,26);
    if(s==PN_OK)s=pn_w_text_ex(font,f,value,lx+STEP_BTN_W+2,by+STEP_BTN_H/2+10,rx-(lx+STEP_BTN_W)-4,PN_ALIGN_CENTER,PN_UI_INK,true);
    return s;
}

/// 绘制样式与显示页的统一导航卡或开关卡。/ Draw a unified navigation or toggle card on the style-and-display tab.
static pn_status_t draw_style_cell(pn_font_t *font,pn_frame_t *f,unsigned index,const char *value,const char *subtitle,bool on,int x,int y,bool selected){
    const char *label=style_cells[index].label;
    pn_w_round_fill(f,x+2,y+2,STYLE_CELL_W-4,STYLE_CELL_H,14,PN_UI_SELECT);
    pn_w_round_fill(f,x,y,STYLE_CELL_W,STYLE_CELL_H,14,PN_UI_PAPER);
    pn_w_round_stroke(f,x,y,STYLE_CELL_W,STYLE_CELL_H,14,selected?2.5f:1.5f,selected?PN_UI_INK:9);
    if(style_cells[index].toggle){
        pn_status_t s=pn_font_size(font,25);
        if(s==PN_OK)s=pn_w_text_ex(font,f,label,x+18,y+48,186,PN_ALIGN_LEFT,PN_UI_INK,true);
        if(s==PN_OK && subtitle && *subtitle){
            s=pn_font_size(font,19);
            if(s==PN_OK)s=pn_w_text_ex(font,f,subtitle,x+18,y+84,186,PN_ALIGN_LEFT,5,false);
        }
        pn_w_toggle(f,x+218,y+40,on);
        return s;
    }
    pn_status_t s=pn_font_size(font,22);
    if(s==PN_OK)s=pn_w_text_ex(font,f,label,x+18,y+36,236,PN_ALIGN_LEFT,5,false);
    if(s==PN_OK)s=pn_font_size(font,25);
    if(s==PN_OK)s=pn_w_text_ex(font,f,value,x+18,y+84,236,PN_ALIGN_LEFT,PN_UI_INK,true);
    pn_w_icon(f,PN_ICON_CHEVRON,x+264,y+47,22,6);
    return s;
}

pn_status_t pn_typeset_panel_draw(pn_font_t *font,pn_frame_t *f,const pn_style_t *st,const pn_typeset_panel_t *panel){
    static const char *const gpresets[4]={"舒适","紧凑","大字","我的方案"};
    static const char *const clarities[4]={"标准","清晰","锐利","黑白"};
    static const char *const gstyles[4]={"关闭","虚线","点线","实线"};
    unsigned tab=panel && panel->tab<PN_TYPESET_TAB_COUNT?panel->tab:PN_TYPESET_TAB_BASIC;
    pn_status_t s=pn_w_header(font,f,panel->book_scope?"< 返回":"< 设置",panel->book_scope?"本书排版":"全局排版",NULL);
    if(s==PN_OK){s=pn_font_size(font,24);if(s==PN_OK)s=pn_w_text_ex(font,f,"恢复默认",480,100,172,PN_ALIGN_RIGHT,5,false);}
    // 顶部实时段落预览：标题完整显示，无内嵌遮挡按钮，轻点整卡进入 1:1 全屏预览。
    // Top live paragraph preview: full caption without embedded overlapping buttons; tap anywhere for 1:1 full-screen preview.
    pn_w_round_fill(f,PREVIEW_X+2,PREVIEW_Y+2,PREVIEW_W-4,PREVIEW_H,16,PN_UI_SELECT);
    pn_w_round_fill(f,PREVIEW_X,PREVIEW_Y,PREVIEW_W,PREVIEW_H,16,PN_UI_PAPER);
    pn_w_round_stroke(f,PREVIEW_X,PREVIEW_Y,PREVIEW_W,PREVIEW_H,16,1.5f,9);
    if(s==PN_OK){
        s=pn_font_size(font,20);
        if(s==PN_OK)s=pn_w_text_ex(font,f,panel->book_scope?panel->book_scope:"全局排版预览",PREVIEW_X+16,PREVIEW_Y+29,410,PN_ALIGN_LEFT,5,true);
        if(s==PN_OK)s=pn_w_text_ex(font,f,"全屏预览 >",PREVIEW_X+436,PREVIEW_Y+29,168,PN_ALIGN_RIGHT,PN_UI_INK,true);
    }
    pn_frame_rect(f,PREVIEW_X+16,PREVIEW_HEADER_Y,PREVIEW_W-32,1,PN_UI_SELECT);
    if(s==PN_OK && panel->notice && *panel->notice){
        s=pn_font_size(font,24);
        if(s==PN_OK)s=pn_w_text_lines_ex(font,f,panel->notice,PREVIEW_X+18,PREVIEW_HEADER_Y+48,PREVIEW_W-36,2,34,PN_UI_INK,true);
    }else if(s==PN_OK){
        pn_font_t *sample=panel->body?panel->body:font;
        bool ui_size=sample->interface_text;sample->interface_text=false;
        pn_font_t *prior=pn_w_reading_fallback(panel->sample_fallback);
        int saved_weight=pn_font_weight_level(sample),saved_clarity=pn_font_clarity_level(sample);
        int saved_px=sample->pixels,px=(int)st->pixels*2/3;if(px>34)px=34;if(px<22)px=22;
        int inset=pn_style_margin_left(st)/2;if(inset<14)inset=14;if(inset>52)inset=52;
        int pitch=px*(int)st->line_percent/100;if(pitch<px+4)pitch=px+4;
        int text_top=PREVIEW_HEADER_Y+12,text_bottom=PREVIEW_Y+PREVIEW_H-10;
        unsigned used=0;
        s=pn_font_size(sample,px);
        if(s==PN_OK)s=pn_font_weight(sample,st->weight);
        if(s==PN_OK)s=pn_font_clarity(sample,st->clarity);
        if(s==PN_OK && st->vertical){
            s=pn_typeset_preview_columns(sample,f,"字与字之间，留出恰好的距离。让阅读回到舒适，把时间留给文字。",PREVIEW_X+inset,text_top,PREVIEW_X+PREVIEW_W-inset,text_bottom,pitch,px,0,st);
        }else if(s==PN_OK){
            int ascent=px*4/5,descent=px/5;(void)pn_font_vertical(sample,&ascent,&descent);
            int first_base=text_top+ascent+2;
            int avail=text_bottom-first_base-descent;
            unsigned room=avail>=0?1u+(unsigned)(avail/pitch):1u;
            if(room>3u)room=3u;
            s=pn_w_text_flow(sample,f,"字与字之间，留出恰好的距离。让阅读回到舒适，把时间留给文字。",PREVIEW_X+inset,first_base,PREVIEW_W-2*inset,room,pitch,px*(int)st->indent_em,px*64*(int)st->tracking_percent/100,&used);
            if(s==PN_OK && st->reading_line){
                int gap=pitch-ascent-descent;if(gap<0)gap=0;
                bool follow=st->reading_line_follow!=0;int thick=pn_style_guide_thickness(st);
                int full_w=PREVIEW_W-2*inset;
                for(unsigned li=0;li<used;li++){
                    int gx0=PREVIEW_X+inset+((follow && li==0)?(px*(int)st->indent_em):0);
                    int gw=full_w-((follow && li==0)?(px*(int)st->indent_em):0);
                    if(follow && li+1==used && used>1)gw=gw*2/3;
                    int gy=first_base+(int)li*pitch+descent+(follow?(px>=36?px/12:3):gap/2)+st->reading_line_offset;
                    if(gy>PREVIEW_HEADER_Y+4 && gy<PREVIEW_Y+PREVIEW_H-4 && gw>0)pn_typeset_preview_guide(f,st->reading_line,st->reading_line_shade,gx0,gw,gy,thick,st->reading_line_dash,st->reading_line_gap,px,follow);
                }
            }
        }
        pn_w_reading_fallback(prior);sample->interface_text=ui_size;
        pn_status_t restored=pn_font_size(sample,saved_px);
        if(restored==PN_OK)restored=pn_font_weight(sample,saved_weight);
        if(restored==PN_OK)restored=pn_font_clarity(sample,saved_clarity);
        if(s==PN_OK)s=restored;
    }
    int chosen=st->pixels==44 && st->line_percent==145 && st->gap_percent==40 && st->margin==32?0:st->pixels==36 && st->line_percent==125 && st->gap_percent==20 && st->margin==24?1:st->pixels==56 && st->line_percent==160 && st->gap_percent==40 && st->margin==32?2:-1;
    if(st->indent_em!=2)chosen=-1;
    if(s==PN_OK){
        // 预设分段与 pn_w_segments_hit 共用几何，采用 26px 字号避免大系统字号下“我的方案”被截断。
        // Presets bar shares geometry with pn_w_segments_hit and uses 26px text so "我的方案" never truncates under Large system text.
        int gap=12,pw=(PN_UI_WIDTH-2*PN_UI_MARGIN-gap*3)/4;
        pn_w_round_fill(f,PN_UI_MARGIN-6,PRESET_Y-6,PN_UI_WIDTH-2*PN_UI_MARGIN+12,PRESET_H+12,PN_UI_CHIP_RADIUS,PN_UI_SURFACE);
        s=pn_font_size(font,26);
        for(unsigned i=0;i<4u && s==PN_OK;i++){
            int px=PN_UI_MARGIN+(int)i*(pw+gap);bool on=(int)i==chosen;
            s=pn_w_text_ex(font,f,gpresets[i],px+4,PRESET_Y+PRESET_H/2+9,pw-8,PN_ALIGN_CENTER,PN_UI_INK,on);
            if(on)pn_w_invert_round(f,px,PRESET_Y,pw,PRESET_H,PN_UI_CHIP_RADIUS-6);
        }
    }
    if(s==PN_OK)s=draw_tab_bar(font,f,tab);

    if(tab==PN_TYPESET_TAB_BASIC){
        if(s==PN_OK)s=draw_direction_card(font,f,st->vertical);
        char vals[GSTYLE_FIELD_COUNT][32];
        snprintf(vals[0],sizeof vals[0],"%u",(unsigned)st->pixels);
        snprintf(vals[1],sizeof vals[1],"%u.%02u",(unsigned)(st->line_percent/100u),(unsigned)(st->line_percent%100u));
        snprintf(vals[2],sizeof vals[2],"%u.%02u",(unsigned)(st->gap_percent/100u),(unsigned)(st->gap_percent%100u));
        if(st->margin_top || st->margin_bottom || st->margin_right_delta || st->margin<16 || st->margin>80)snprintf(vals[3],sizeof vals[3],"自定义");
        else snprintf(vals[3],sizeof vals[3],st->margin<=20?"窄":st->margin<=32?"中":"宽");
        snprintf(vals[4],sizeof vals[4],"%u 字",(unsigned)st->indent_em);
        snprintf(vals[5],sizeof vals[5],"%d%%",(int)st->tracking_percent);
        snprintf(vals[6],sizeof vals[6],"%d",(int)st->weight);
        snprintf(vals[7],sizeof vals[7],"%s",clarities[st->clarity<4?st->clarity:0]);
        for(unsigned i=0;i<GSTYLE_FIELD_COUNT && s==PN_OK;i++){
            int x=STEP_GRID_X+(int)(i%2)*STEP_COL_PITCH;
            int y=STEP_GRID_Y+(int)(i/2)*STEP_ROW_PITCH;
            s=draw_stepper_cell(font,f,i,vals[i],x,y,stepper_cells[i].command==panel->selected_command);
        }
        return s;
    }

    char chapter[32];
    if(st->chapter_scale_percent)snprintf(chapter,sizeof chapter,"%u%%%s",(unsigned)st->chapter_scale_percent,st->chapter_bold?"·加粗":"");
    else snprintf(chapter,sizeof chapter,"%s",pn_style_has_chapter_body(st)?"自定义":"默认");
    if(s==PN_OK)s=pn_w_group(font,f,"字体与装饰",STYLE_GROUP0_Y);
    if(s==PN_OK)s=pn_w_group(font,f,"阅读辅助与栏位",STYLE_GROUP1_Y);
    for(unsigned i=0;i<8u && s==PN_OK;i++){
        int x=STEP_GRID_X+(int)(i%2)*STEP_COL_PITCH;
        int y=style_row_top(i/2);
        const char *value="",*subtitle=NULL;bool on=false;
        switch(style_cells[i].command){
            case PN_SETUI_GSTYLE_FONTS:value=panel->font_label;break;
            case PN_SETUI_GSTYLE_BG:value=st->background==PN_READING_BACKGROUND_EXTERNAL?"自定义":pn_reading_background_name(st->background);break;
            case PN_SETUI_GSTYLE_CHAPTER:value=chapter;break;
            case PN_SETUI_GSTYLE_QUOTE:value=st->quote_flags&PN_STYLE_QUOTE_ENABLED?"开启":"关闭";break;
            case PN_SETUI_GSTYLE_GUIDE:value=gstyles[st->reading_line<4?st->reading_line:0];break;
            case PN_SETUI_STATUS_BAR:value=st->hide_bars?"已隐藏":panel->bar_summary;break;
            case PN_SETUI_GSTYLE_BARS:subtitle=st->vertical?"竖排左右侧栏":"状态栏与页脚";on=!st->hide_bars;break;
            case PN_SETUI_GSTYLE_IMAGES:subtitle="关闭后保留占位";on=!st->hide_images;break;
            default:break;
        }
        s=draw_style_cell(font,f,i,value,subtitle,on,x,y,style_cells[i].command==panel->selected_command);
    }
    return s;
}

int pn_typeset_panel_hit(unsigned tab,int x,int y){
    if(x<PREVIEW_X || x>=PREVIEW_X+PREVIEW_W || y<0 || y>=1216)return -1;
    if(y>=PREVIEW_Y && y<PREVIEW_Y+PREVIEW_H)return PN_SETUI_GSTYLE_PREVIEW;
    int preset=pn_w_segments_hit(4,PRESET_Y,PRESET_H,x,y);
    if(preset==3)return PN_LPICK_OPEN;
    if(preset>=0)return PN_SETUI_GSTYLE_PRESET+preset;
    if(y>=TAB_Y && y<TAB_Y+TAB_H){
        return PN_SETUI_GSTYLE_TAB+(x<TAB_X+TAB_HALF_W?PN_TYPESET_TAB_BASIC:PN_TYPESET_TAB_STYLE);
    }
    if(tab==PN_TYPESET_TAB_BASIC){
        if(y>=DIR_Y && y<DIR_Y+DIR_H){
            if(x>=DIR_SEG_X && x<DIR_SEG_MID)return PN_SETUI_DIRECTION_H;
            if(x>=DIR_SEG_MID && x<DIR_SEG_X+DIR_SEG_W)return PN_SETUI_DIRECTION_V;
            return -1;
        }
        if(y<STEP_GRID_Y)return -1;
        unsigned row=(unsigned)(y-STEP_GRID_Y)/STEP_ROW_PITCH;
        unsigned col=(unsigned)(x-STEP_GRID_X)/STEP_COL_PITCH;
        unsigned index=row*2+col;
        int dx=(x-STEP_GRID_X)%STEP_COL_PITCH,dy=(y-STEP_GRID_Y)%STEP_ROW_PITCH;
        if(index>=GSTYLE_FIELD_COUNT || dx>=STEP_CELL_W || dy>=STEP_CELL_H)return -1;
        int cmd=stepper_cells[index].command;
        if(dy<STEP_HIT_TOP_OFF)return index==3 && dx>=STEP_DETAIL_HIT_X?PN_SETUI_GSTYLE_MARGINS:-1;
        if(dx<STEP_HIT_SIDE_W)return cmd;
        if(dx>=STEP_CELL_W-STEP_HIT_SIDE_W)return cmd+1;
        return -1;
    }
    if(tab==PN_TYPESET_TAB_STYLE){
        int dx=(x-STEP_GRID_X)%STEP_COL_PITCH;
        if(dx>=STYLE_CELL_W)return -1;
        unsigned col=(unsigned)(x-STEP_GRID_X)/STEP_COL_PITCH;
        for(unsigned row=0;row<4u;row++){
            int top=style_row_top(row);
            if(y>=top && y<top+STYLE_CELL_H)return style_cells[row*2+col].command;
        }
    }
    return -1;
}
