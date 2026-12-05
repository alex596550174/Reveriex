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
    GSTYLE_GRID_X=32, GSTYLE_GRID_Y=378, GSTYLE_COL_PITCH=320, GSTYLE_ROW_PITCH=92,
    GSTYLE_CELL_W=300, GSTYLE_CELL_H=76, GSTYLE_FIELD_COUNT=8
};

/// 全局排版主面板的行优先顺序，绘制和命中共用。/ Row-major order shared by painting and hit testing.
static const struct {
    const char *label; ///< 设置名称 / Setting label
    int command; ///< 开启页面、切换选项或减少数值 / Open, toggle or decrement
} gstyle_cells[]={
    {"字号",PN_SETUI_GSTYLE_ADJ},        {"行距",PN_SETUI_GSTYLE_ADJ+2},
    {"段距",PN_SETUI_GSTYLE_ADJ+4},      {"边距",PN_SETUI_GSTYLE_ADJ+6},
    {"首行缩进",PN_SETUI_GSTYLE_ADJ+8},  {"字间距",PN_SETUI_GSTYLE_ADJ+10},
    {"字重",PN_SETUI_GSTYLE_ADJ+12},     {"清晰度",PN_SETUI_GSTYLE_ADJ+14},
    {"阅读线微调",PN_SETUI_GSTYLE_GUIDE},{"章节标题",PN_SETUI_GSTYLE_CHAPTER},
    {"引号格式",PN_SETUI_GSTYLE_QUOTE},  {"状态栏设置",PN_SETUI_STATUS_BAR},
    {"背景",PN_SETUI_GSTYLE_BG},         {"书内图片",PN_SETUI_GSTYLE_IMAGES},
    {"上下栏",PN_SETUI_GSTYLE_BARS},      {"正文字体",PN_SETUI_GSTYLE_FONTS}
};
#define GSTYLE_CELL_COUNT (sizeof gstyle_cells / sizeof gstyle_cells[0])

static pn_status_t draw_gstyle_cell(pn_font_t *font,pn_frame_t *f,unsigned index,const char *value,int x,int y,bool selected){
    const char *label=gstyle_cells[index].label;
    int cmd=gstyle_cells[index].command;
    bool link=cmd==PN_SETUI_GSTYLE_GUIDE || cmd==PN_SETUI_STATUS_BAR || cmd==PN_SETUI_GSTYLE_QUOTE;
    if(link)pn_w_round_fill(f,x,y,GSTYLE_CELL_W,GSTYLE_CELL_H,12,PN_UI_SURFACE);
    pn_w_round_stroke(f,x,y,GSTYLE_CELL_W,GSTYLE_CELL_H,12,selected?2.0f:1.5f,selected?PN_UI_INK:9);
    if(link){
        pn_w_icon(f,PN_ICON_CHEVRON,x+266,y+27,22,6);
        pn_status_t s=pn_font_size(font,22);
        if(s==PN_OK)s=pn_w_text_ex(font,f,label,x+14,y+46,156,PN_ALIGN_LEFT,PN_UI_INK,true);
        if(s==PN_OK)s=pn_font_size(font,20);
        if(s==PN_OK)s=pn_w_text_ex(font,f,value,x+148,y+46,112,PN_ALIGN_RIGHT,5,false);
        return s;
    }
    if(cmd==PN_SETUI_GSTYLE_IMAGES || cmd==PN_SETUI_GSTYLE_BARS){
        const char *hint=cmd==PN_SETUI_GSTYLE_IMAGES?"关闭后保留占位":"状态栏与页脚";
        pn_status_t s=pn_font_size(font,24);
        if(s==PN_OK)s=pn_w_text(font,f,label,x+12,y+31,170,PN_ALIGN_LEFT);
        if(s==PN_OK)s=pn_w_text_ex(font,f,value,x+12,y+44,276,PN_ALIGN_RIGHT,PN_UI_INK,true);
        if(s==PN_OK)s=pn_font_size(font,18);
        if(s==PN_OK)s=pn_w_text_ex(font,f,hint,x+12,y+58,180,PN_ALIGN_LEFT,5,false);
        return s;
    }
    pn_status_t s=pn_font_size(font,20);
    if(s==PN_OK)s=pn_w_text_ex(font,f,label,x+12,y+23,276,PN_ALIGN_LEFT,5,false);
    if(index==3 && s==PN_OK)s=pn_w_text_ex(font,f,"详调 >",x+12,y+23,276,PN_ALIGN_RIGHT,4,true);
    if(index>=GSTYLE_FIELD_COUNT){
        pn_w_icon(f,PN_ICON_CHEVRON,x+262,y+41,22,6);
        if(s==PN_OK)s=pn_font_size(font,24);
        if(s==PN_OK)s=pn_w_text_ex(font,f,value,x+12,y+63,244,PN_ALIGN_LEFT,PN_UI_INK,true);
        return s;
    }
    bool choice=index==3 || index==6 || index==7;
    pn_w_round_fill(f,x+8,y+30,62,38,8,PN_UI_SURFACE);pn_w_round_stroke(f,x+8,y+30,62,38,8,1.0f,11);
    pn_w_round_fill(f,x+230,y+30,62,38,8,PN_UI_SURFACE);pn_w_round_stroke(f,x+230,y+30,62,38,8,1.0f,11);
    pn_w_icon(f,choice?PN_ICON_BACK:PN_ICON_MINUS,x+28,y+38,22,PN_UI_INK);
    pn_w_icon(f,choice?PN_ICON_CHEVRON:PN_ICON_PLUS,x+250,y+38,22,PN_UI_INK);
    if(s==PN_OK)s=pn_font_size(font,24);
    if(s==PN_OK)s=pn_w_text_ex(font,f,value,x+72,y+58,156,PN_ALIGN_CENTER,PN_UI_INK,true);
    return s;
}
pn_status_t pn_typeset_panel_draw(pn_font_t *font,pn_frame_t *f,const pn_style_t *st,const pn_typeset_panel_t *panel){
    static const char *const gpresets[4]={"舒适","紧凑","大字","我的方案"};
    static const char *const clarities[4]={"标准","清晰","锐利","黑白"};
    static const char *const gstyles[4]={"关闭","虚线","点线","实线"};
    pn_status_t s=pn_w_header(font,f,panel->book_scope?"< 返回":"< 设置",panel->book_scope?"本书排版":"全局排版",NULL);
    if(s==PN_OK){s=pn_font_size(font,24);if(s==PN_OK)s=pn_w_text_ex(font,f,"恢复默认",480,100,172,PN_ALIGN_RIGHT,5,false);}
    // 顶部实时段落预览（轻点进入 1:1 全屏预览）。/ Top live paragraph preview (tap for 1:1 full-screen preview).
    pn_w_round_fill(f,34,140,616,154,16,PN_UI_SELECT);
    pn_w_round_fill(f,32,138,620,154,16,PN_UI_PAPER);
    pn_w_round_stroke(f,32,138,620,154,16,1.5f,9);
    if(s==PN_OK){s=pn_font_size(font,20);if(s==PN_OK)s=pn_w_text_ex(font,f,panel->book_scope?panel->book_scope:"全局排版预览",48,164,176,PN_ALIGN_LEFT,5,true);}
    if(s==PN_OK)s=pn_w_button(font,f,st->vertical?"阅读方向 · 竖排":"阅读方向 · 横排",228,138,218,48,0);
    if(s==PN_OK)s=pn_w_text_ex(font,f,"全屏预览 >",450,164,186,PN_ALIGN_RIGHT,PN_UI_INK,true);
    if(s==PN_OK && panel->notice && *panel->notice){
        s=pn_w_text_lines_ex(font,f,panel->notice,50,224,580,2,32,PN_UI_INK,true);
    }else if(s==PN_OK){
        pn_font_t *sample=panel->body?panel->body:font;
        bool ui_size=sample->interface_text;sample->interface_text=false;
        pn_font_t *prior=pn_w_reading_fallback(panel->sample_fallback);
        int saved_weight=pn_font_weight_level(sample),saved_clarity=pn_font_clarity_level(sample);
        int saved_px=sample->pixels,px=(int)st->pixels*2/3;if(px>34)px=34;if(px<22)px=22;
        int inset=pn_style_margin_left(st)/2;if(inset<14)inset=14;if(inset>52)inset=52;
        int pitch=px*(int)st->line_percent/100;if(pitch<px+4)pitch=px+4;
        unsigned room=(unsigned)(112/pitch);if(room<2 && pitch<=56)room=2;if(room<1)room=1;if(room>3)room=3;
        unsigned used=0;
        s=pn_font_size(sample,px);
        if(s==PN_OK)s=pn_font_weight(sample,st->weight);
        if(s==PN_OK)s=pn_font_clarity(sample,st->clarity);
        if(s==PN_OK && st->vertical)s=pn_typeset_preview_columns(sample,f,"字与字之间，留出恰好的距离。让阅读回到舒适，把时间留给文字。",32+inset,191,652-inset,286,pitch,px,0,st);
        else if(s==PN_OK)s=pn_w_text_flow(sample,f,"字与字之间，留出恰好的距离。让阅读回到舒适，把时间留给文字。",32+inset,174+px,620-2*inset,room,pitch,px*(int)st->indent_em,px*64*(int)st->tracking_percent/100,&used);
        if(s==PN_OK && !st->vertical && st->reading_line){
            int ascent=px*4/5,descent=px/5;(void)pn_font_vertical(sample,&ascent,&descent);
            int gap=pitch-ascent-descent;if(gap<0)gap=0;
            bool follow=st->reading_line_follow!=0;int thick=pn_style_guide_thickness(st);
            int full_w=620-2*inset;
            for(unsigned li=0;li<used;li++){
                int gx0=32+inset+((follow && li==0)?(px*(int)st->indent_em):0);
                int gw=full_w-((follow && li==0)?(px*(int)st->indent_em):0);
                if(follow && li+1==used && used>1)gw=gw*2/3;
                int gy=174+px+(int)li*pitch+descent+(follow?(px>=36?px/12:3):gap/2)+st->reading_line_offset;
                if(gy>174 && gy<288 && gw>0)pn_typeset_preview_guide(f,st->reading_line,st->reading_line_shade,gx0,gw,gy,thick,st->reading_line_dash,st->reading_line_gap,px,follow);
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
    if(s==PN_OK)s=pn_w_segments(font,f,gpresets,NULL,4,chosen,306,56);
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
    char chapter[32];
    if(st->chapter_scale_percent)snprintf(chapter,sizeof chapter,"%u%%%s",(unsigned)st->chapter_scale_percent,st->chapter_bold?"·加粗":"");
    else snprintf(chapter,sizeof chapter,"%s",pn_style_has_chapter_body(st)?"自定义":"默认");

    for(unsigned i=0;i<GSTYLE_CELL_COUNT && s==PN_OK;i++){
        int x=GSTYLE_GRID_X+(int)(i%2)*GSTYLE_COL_PITCH;
        int y=GSTYLE_GRID_Y+(int)(i/2)*GSTYLE_ROW_PITCH;
        const char *value;
        switch(gstyle_cells[i].command){
            case PN_SETUI_GSTYLE_GUIDE:value=gstyles[st->reading_line<4?st->reading_line:0];break;
            case PN_SETUI_GSTYLE_CHAPTER:value=chapter;break;
            case PN_SETUI_GSTYLE_QUOTE:value=st->quote_flags&PN_STYLE_QUOTE_ENABLED?"开启":"关闭";break;
            case PN_SETUI_STATUS_BAR:value=st->hide_bars?"已隐藏":panel->bar_summary;break;
            case PN_SETUI_GSTYLE_BG:value=st->background==PN_READING_BACKGROUND_EXTERNAL?"自定义":pn_reading_background_name(st->background);break;
            case PN_SETUI_GSTYLE_IMAGES:value=st->hide_images?"不显示":"显示";break;
            case PN_SETUI_GSTYLE_BARS:value=st->hide_bars?"隐藏":"显示";break;
            case PN_SETUI_GSTYLE_FONTS:value=panel->font_label;break;
            default:value=vals[i];break;
        }
        s=draw_gstyle_cell(font,f,i,value,x,y,gstyle_cells[i].command==panel->selected_command);
    }
    return s;
}
int pn_typeset_panel_hit(int x,int y){
    if(x<GSTYLE_GRID_X || x>=652 || y<0 || y>=1216)return -1;
    if(y>=138 && y<190 && x>=228 && x<446)return PN_SETUI_DIRECTION;
    if(y>=138 && y<292)return PN_SETUI_GSTYLE_PREVIEW;
    int preset=pn_w_segments_hit(4,306,56,x,y);if(preset==3)return PN_LPICK_OPEN;if(preset>=0)return PN_SETUI_GSTYLE_PRESET+preset;
    if(y<GSTYLE_GRID_Y)return -1;
    unsigned row=(unsigned)(y-GSTYLE_GRID_Y)/GSTYLE_ROW_PITCH;
    unsigned col=(unsigned)(x-GSTYLE_GRID_X)/GSTYLE_COL_PITCH;
    unsigned index=row*2+col;
    int dx=(x-GSTYLE_GRID_X)%GSTYLE_COL_PITCH,dy=(y-GSTYLE_GRID_Y)%GSTYLE_ROW_PITCH;
    if(index>=GSTYLE_CELL_COUNT || dx>=GSTYLE_CELL_W || dy>=GSTYLE_CELL_H)return -1;
    int cmd=gstyle_cells[index].command;
    if(index>=GSTYLE_FIELD_COUNT)return cmd;
    if(dy>=30){
        if(dx<82)return cmd;
        if(dx>=218)return cmd+1;
    }
    if(index==3)return PN_SETUI_GSTYLE_MARGINS;
    return -1;
}
