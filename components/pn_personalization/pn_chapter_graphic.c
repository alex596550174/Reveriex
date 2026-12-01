/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_chapter_press.h"
#include <stdio.h>

// 统一使用 1024 单位栏宽；字与线直接排进当前纸面。/ Set live type and rules on the current paper in a 1024-unit column.
typedef struct {
    pn_font_t *font;
    pn_frame_t frame;
    int x,y,w;
    char number[8];
    pn_status_t status;
} graphic_t;

static int px(const graphic_t *g,int units){return pn_press_scale(units,g->w);}
static void rule(graphic_t *g,int x1,int y1,int x2,int y2,int weight,uint8_t gray){
    float stroke=weight*(float)g->w/1024;
    pn_w_line(&g->frame,g->x+px(g,x1),g->y+px(g,y1),g->x+px(g,x2),g->y+px(g,y2),stroke<1?1:stroke,gray);
}
static void slab(graphic_t *g,int x,int y,int w,int h,uint8_t gray){
    int left=px(g,x),top=px(g,y),width=px(g,x+w)-left,height=px(g,y+h)-top;
    pn_frame_rect(&g->frame,g->x+left,g->y+top,width>0?width:1,height>0?height:1,gray);
}
// 斜边以扫描行填充，用于叠影、箭头和菱形。/ Fill trapezoids by scanline for shadows, arrows and diamonds.
static void taper(graphic_t *g,int top,int bottom,int left1,int right1,int left2,int right2,uint8_t ink){
    int y1=px(g,top),y2=px(g,bottom),rows=y2-y1;
    if(rows<1)return;
    int a=px(g,left1),b=px(g,right1),da=px(g,left2)-a,db=px(g,right2)-b;
    for(int i=0;i<rows;i++){
        int l=a+da*(2*i+1)/(2*rows),r=b+db*(2*i+1)/(2*rows);
        if(r>l)pn_frame_rect(&g->frame,g->x+l,g->y+y1+i,r-l,1,ink);
    }
}
static void diamond(graphic_t *g,int x,int y,int radius,uint8_t ink){
    taper(g,y-radius,y,x,x,x-radius,x+radius,ink);
    taper(g,y,y+radius,x-radius,x+radius,x,x,ink);
}
static void disc(graphic_t *g,int x,int y,int r,uint8_t ink){
    pn_w_dot(&g->frame,g->x+px(g,x),g->y+px(g,y),px(g,r),ink);
}
static void draw_number(graphic_t *g,int x,int baseline,int width,int em,uint8_t gray,bool bold,bool italic){
    if(!g->number[0] || g->status!=PN_OK)return;
    int size=px(g,em),room=px(g,width);
    if(size<7 || room<8)return;
    size=size>128?128:size<8?8:size;
    g->status=pn_font_size(g->font,size);
    int measured=0;
    if(g->status==PN_OK)g->status=pn_w_text_width(g->font,g->number,&measured);
    if(g->status==PN_OK && measured>room){
        int fit=size*room/measured;
        if(fit<8)return;
        g->status=pn_font_size(g->font,fit);
    }
    if(g->status==PN_OK)g->status=pn_w_text_slant_ex(g->font,&g->frame,g->number,g->x+px(g,x),g->y+px(g,baseline),
                                                     room,PN_ALIGN_CENTER,gray,bold,italic);
}
static void circled(graphic_t *g,int x,int y,int r){
    disc(g,x,y,r,1);
    pn_w_ring(&g->frame,g->x+px(g,x),g->y+px(g,y),px(g,r-7),g->w>=420?1.8f:1.0f,15);
    draw_number(g,x-r+13,y+r/3,2*r-26,r*11/10,15,false,false);
}
static void arrows(graphic_t *g,int x,int y,int r){
    for(int i=0;i<3;i++,x+=r+5){
        taper(g,y-r,y,x+r,x+r,x,x+r,15);
        taper(g,y,y+r,x,x+r,x+r,x+r,15);
    }
}
// 两次裁切同一字形，中缝显出原纸，支持自选底图。/ Clip one numeral into two impressions, leaving real paper visible through the cut.
static void cut_number(graphic_t *g,int x,int baseline,int width,int em,int cut,int gap,int shift){
    pn_frame_t saved=g->frame;
    int base=g->y,upper=base+px(g,cut),lower=base+px(g,cut+gap);
    if(upper>0){
        if(g->frame.height>upper)g->frame.height=upper;
        draw_number(g,x,baseline,width,em,1,true,false);
    }
    g->frame=saved;
    if(lower<0)lower=0;
    if(lower<saved.height){
        g->frame.pixels+=(size_t)lower*saved.stride;g->frame.height-=lower;g->y=base-lower;
        draw_number(g,x+shift,baseline,width,em,1,true,false);
    }
    g->frame=saved;g->y=base;
}
// 题签的上边线为章号留出开口，第二层纸只露出右侧和下缘。/ The ordinal interrupts the top rule; the offset sheet shows along the right and bottom.
static void ticket(graphic_t *g,int right,int bottom,bool small){
    int left=small?4:35,top=small?18:45,back=small?8:13;
    int gap_left=small?20:69,gap_right=small?106:186;
    rule(g,left,top,g->number[0]?gap_left:right,top,3,1);
    if(g->number[0]){
        rule(g,gap_right,top,right,top,3,1);
        draw_number(g,gap_left+4,small?39:70,gap_right-gap_left-8,small?42:67,1,true,false);
    }
    rule(g,left,top,left,bottom,3,1);rule(g,left,bottom,right,bottom,3,1);rule(g,right,bottom,right,top,3,1);
    rule(g,right,top+back,right+back,top+back,3,6);rule(g,right+back,top+back,right+back,bottom+back,3,6);
    rule(g,right+back,bottom+back,left+back,bottom+back,3,6);rule(g,left+back,bottom+back,left+back,bottom,3,6);
}
static void compact(graphic_t *g,unsigned design){
    // 长题名下移，章号行保留该款的识别特征。/ Carry the defining motif into a compact number line above a long title.
    switch(design){
        case PN_CHAPTER_TICKET:ticket(g,152,63,true);break;
        case PN_CHAPTER_FAULT:
            if(g->number[0])cut_number(g,0,66,112,74,37,5,11);
            else rule(g,0,40,90,40,3,2);
            break;
        case PN_CHAPTER_OPEN_FRAME:
            rule(g,12,4,12,74,5,1);rule(g,12,4,155,18,3,2);rule(g,12,74,155,59,3,2);
            draw_number(g,34,57,100,50,0,true,false);break;
        case PN_CHAPTER_RISING_SLASH:
            draw_number(g,0,61,108,71,1,false,false);rule(g,103,74,173,3,3,5);break;
        case PN_CHAPTER_RAISED_LABEL:
            rule(g,17,24,183,24,3,1);rule(g,17,24,7,71,3,1);rule(g,7,71,173,71,3,1);rule(g,173,71,183,24,3,1);
            draw_number(g,40,61,100,48,0,true,true);break;
        case PN_CHAPTER_ARROW_BAND:
            slab(g,0,10,235,58,1);draw_number(g,2,56,114,54,15,true,false);arrows(g,155,39,11);break;
        case PN_CHAPTER_CROSS_RULE:
            draw_number(g,0,53,106,56,0,false,false);rule(g,114,8,114,80,3,2);rule(g,0,59,240,59,3,2);break;
        case PN_CHAPTER_SPLIT_REGISTER:
            cut_number(g,0,66,110,72,36,7,0);slab(g,126,37,56,5,1);break;
        case PN_CHAPTER_ROUND_BADGE:
            circled(g,49,38,35);rule(g,90,63,220,63,2,4);
            for(int i=0;i<3;i++)disc(g,194+12*i,51,3,2);
            break;
        case PN_CHAPTER_DIAMOND_TAB:
            diamond(g,40,33,30,3);diamond(g,68,55,19,8);draw_number(g,98,54,102,54,1,true,true);
            taper(g,62,72,95,275,88,268,9);break;
        default:break;
    }
}
pn_status_t pn_chapter_graphic_draw(pn_font_t *font,pn_frame_t *frame,unsigned design,int x,int y,int width,int title_end,uint16_t mark,bool stacked){
    graphic_t g={.font=font,.frame=*frame,.x=x,.y=y,.w=width,.status=PN_OK};
    if(mark>=2 && mark!=PN_CHAPTER_PLAIN_START)snprintf(g.number,sizeof g.number,"%02u",(unsigned)((mark&~PN_CHAPTER_KEEP_NUMBER)-2));
    int saved=font->pixels;
    int end=(title_end*1024+width/2)/width;
    if(stacked)compact(&g,design);
    else switch(design){
        case PN_CHAPTER_TICKET:{
            int right=end+69;
            if(right<328)right=328;
            if(right>974)right=974;
            ticket(&g,right,178,false);break;
        }
        case PN_CHAPTER_FAULT:
            cut_number(&g,12,172,232,176,89,9,25);
            rule(&g,265,67,369,67,3,3);break;
        case PN_CHAPTER_OPEN_FRAME:
            rule(&g,56,18,56,216,13,11);rule(&g,56,216,275,183,8,11);
            rule(&g,67,11,67,205,5,1);rule(&g,67,11,280,43,4,1);rule(&g,280,43,280,57,3,1);
            rule(&g,67,205,280,174,4,1);rule(&g,280,174,280,160,3,1);
            draw_number(&g,end+35,145,102,78,0,true,false);
            break;
        case PN_CHAPTER_RISING_SLASH:
            draw_number(&g,34,157,267,178,1,false,false);
            rule(&g,246,208,438,13,3,6);break;
        case PN_CHAPTER_RAISED_LABEL:{
            int height=g.frame.height,lip=y+px(&g,74);
            if(g.frame.height>lip)g.frame.height=lip;
            draw_number(&g,358,96,277,126,4,true,true);
            g.frame.height=height;
            taper(&g,193,205,105,890,102,887,9);
            taper(&g,97,193,918,931,892,904,9);
            rule(&g,146,74,891,74,5,1);rule(&g,891,74,914,86,5,1);rule(&g,914,86,922,101,5,1);
            rule(&g,922,101,893,190,5,1);rule(&g,893,190,108,190,5,1);rule(&g,108,190,146,74,5,1);
            rule(&g,170,134,275,134,2,5);rule(&g,748,134,852,134,2,5);break;
        }
        case PN_CHAPTER_ARROW_BAND:
            rule(&g,564,13,950,13,4,4);rule(&g,950,13,950,208,4,2);rule(&g,950,208,539,208,4,4);
            draw_number(&g,43,69,137,82,2,true,false);
            slab(&g,35,78,823,4,1);slab(&g,35,88,823,104,1);arrows(&g,738,140,18);break;
        case PN_CHAPTER_CROSS_RULE:
            draw_number(&g,41,110,185,123,1,false,false);
            rule(&g,251,17,251,159,3,4);slab(&g,247,19,8,59,1);
            rule(&g,35,132,956,132,3,3);slab(&g,868,129,88,7,1);break;
        case PN_CHAPTER_SPLIT_REGISTER:{
            // 章号上下半部共用起点，切口与两侧短横共用题名字面中线。/ Keep both numeral halves on one origin and center the cut and flanking rules on the title ink.
            const int center=83;
            cut_number(&g,30,center+55,205,151,center-4,8,0);
            slab(&g,242,center-3,42,7,1);slab(&g,end+16,center-3,47,7,1);break;
        }
        case PN_CHAPTER_ROUND_BADGE:
            circled(&g,118,84,66);
            rule(&g,31,159,114,159,3,3);rule(&g,114,159,153,171,3,3);rule(&g,153,171,153,159,3,3);rule(&g,153,159,948,159,3,3);
            for(int i=0;i<3;i++)disc(&g,866+i*32,137,8,2);
            break;
        case PN_CHAPTER_DIAMOND_TAB:{
            int tail=end+16,band_end=tail+160;
            diamond(&g,95,78,58,2);diamond(&g,131,116,38,15);diamond(&g,137,120,29,7);
            draw_number(&g,tail,117,166,110,3,true,true);
            for(int i=0;i<7;i++){
                int l=214+(band_end-214)*i/7,r=214+(band_end-214)*(i+1)/7;
                taper(&g,139,154,l,r,l-10,r-10,(uint8_t)(6+i));
            }
            break;
        }
        default:g.status=PN_INVALID;break;
    }
    pn_status_t restored=pn_font_size(font,saved);return g.status==PN_OK?restored:g.status;
}
