/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_chapter_press.h"
#include <stdio.h>

// 几何数字的中心线，坐标网格 24 × 40。每段由控制点和终点定义。/ Geometric numeral centerlines on a 24 × 40 grid, with a control point and endpoint per segment.
typedef struct {
    uint8_t cx,cy,x,y;
} bend_t;
typedef struct {
    uint8_t x,y,count;
    bend_t path[12];
} numeral_t;
static const numeral_t numerals[10]={
    {12,0,6,{{24,0,24,10},{24,30,24,30},{24,40,12,40},{0,40,0,30},{0,10,0,10},{0,0,12,0}}},
    {4,8,2,{{14,0,14,0},{14,40,14,40}}},
    {0,8,5,{{0,0,12,0},{24,0,24,9},{24,15,18,21},{0,39,0,40},{24,40,24,40}}},
    {0,6,8,{{0,0,8,0},{24,0,24,9},{24,19,12,19},{7,19,7,19},{24,19,24,28},{24,40,15,40},{0,40,0,34},{0,33,0,33}}},
    {21,40,4,{{21,0,21,0},{16,0,16,0},{0,26,0,26},{24,26,24,26}}},
    {23,0,7,{{2,0,2,0},{1,20,1,20},{5,16,12,16},{24,16,24,27},{24,40,13,40},{1,40,0,33},{0,32,0,32}}},
    {21,3,8,{{18,0,13,0},{0,0,0,15},{0,30,0,30},{0,40,12,40},{24,40,24,29},{24,18,13,18},{3,18,0,24},{0,27,0,27}}},
    {0,0,2,{{24,0,24,0},{7,40,7,40}}},
    {12,19,8,{{0,19,0,9},{0,0,12,0},{24,0,24,9},{24,19,12,19},{0,19,0,30},{0,40,12,40},{24,40,24,30},{24,19,12,19}}},
    {2,37,8,{{5,40,11,40},{24,40,24,25},{24,10,24,10},{24,0,12,0},{0,0,0,11},{0,22,11,22},{21,22,24,16},{24,14,24,14}}}
};

static void draw_digit(pn_frame_t *frame,unsigned digit,float left,float top,float w,float h,float stroke,uint8_t ink){
    // 三横笔画之间至少留下字腔，缩略图中的 3、8、9 仍可分辨。/ Preserve the apertures of 3, 8 and 9 even in compact landscape-shaped numeral boxes.
    if(stroke>h*.155f)stroke=h*.155f;
    if(stroke>w*.36f)stroke=w*.36f;
    const numeral_t *form=&numerals[digit];
    float xscale=(w-stroke)/24,yscale=(h-stroke)/40;
    left+=stroke/2;top+=stroke/2;
    float x=left+form->x*xscale,y=top+form->y*yscale;
    for(unsigned i=0;i<form->count;i++){
        const bend_t *b=&form->path[i];
        float ex=left+b->x*xscale,ey=top+b->y*yscale;
        if(b->cx==b->x && b->cy==b->y){
            pn_w_line(frame,x,y,ex,ey,stroke,ink);
        }else{
            float cx=left+b->cx*xscale,cy=top+b->cy*yscale,px=x,py=y;
            for(int part=1;part<=6;part++){
                float t=part/6.0f,u=1-t;
                float nx=u*u*x+2*u*t*cx+t*t*ex,ny=u*u*y+2*u*t*cy+t*t*ey;
                pn_w_line(frame,px,py,nx,ny,stroke,ink);px=nx;py=ny;
            }
        }
        x=ex;y=ey;
    }
}
static void draw_number(pn_frame_t *frame,unsigned ordinal,int x,int y,int width,int height,int weight,uint8_t ink){
    if(width<4 || height<4)return;
    char text[8];int count=snprintf(text,sizeof text,"%02u",ordinal);
    // 多位数等比收小，保持字腔和字间距清楚。/ Shrink longer numbers proportionally to keep counters and spacing open.
    if(count>2){int fit=height*2/count;y+=(height-fit)/2;height=fit;}
    float pitch=(float)width/count,gap=pitch*0.12f,body=pitch-gap;
    float stroke=body*weight/100;
    if(stroke<1.2f)stroke=1.2f;
    for(int i=0;i<count;i++)draw_digit(frame,(unsigned)(text[i]-'0'),x+pitch*i+gap/2,y,body,height,stroke,ink);
}
typedef struct {
    pn_frame_t *frame;
    int x,y,width;
} grid_t;
static void block(const grid_t *g,int x,int y,int w,int h){
    int l=pn_press_scale(x,g->width),t=pn_press_scale(y,g->width);
    int width=pn_press_scale(x+w,g->width)-l,height=pn_press_scale(y+h,g->width)-t;
    pn_frame_rect(g->frame,g->x+l,g->y+t,width>0?width:1,height>0?height:1,0);
}
static void slash(const grid_t *g,int x1,int y1,int x2,int y2){
    pn_w_line(g->frame,g->x+pn_press_scale(x1,g->width),g->y+pn_press_scale(y1,g->width),
              g->x+pn_press_scale(x2,g->width),g->y+pn_press_scale(y2,g->width),g->width>=500?2:1,0);
}
typedef struct {int width,height;const uint8_t *data;} ornament_t;
#include "pn_chapter_ornaments.inc"

// 按印版的一段横向采样，仅在纸面叠墨，无整页临时画布。/ Sample a horizontal range of a plate, depositing ink on the existing paper.
static void ink_strip(pn_frame_t *frame,const ornament_t *o,int source_x,int source_w,int x,int y,int w,int h){
    if(w<=0 || h<=0 || source_w<=0)return;
    for(int row=0;row<h;row++){
        int sy=(row*2+1)*o->height/(2*h);
        for(int col=0;col<w;col++){
            int sx=source_x+(col*2+1)*source_w/(2*w);
            unsigned ink=(o->data[sy*((o->width+1)/2)+sx/2]>>((sx&1)*4))&15u;
            if(ink){int paper=pn_frame_get(frame,x+col,y+row);pn_frame_pixel(frame,x+col,y+row,(uint8_t)((paper*(15-ink)+7)/15));}
        }
    }
}
static void ornament(const grid_t *g,int x,int y,const ornament_t *small,const ornament_t *large){
    int reference=g->width<390?268:620;
    const ornament_t *o=reference==268?small:large;
    int w=(o->width*g->width+reference/2)/reference,h=(o->height*g->width+reference/2)/reference;
    ink_strip(g->frame,o,0,o->width,g->x+pn_press_scale(x,g->width),g->y+pn_press_scale(y,g->width),w,h);
}
static void rule_box(const grid_t *g,int x,int y,int w,int h,int weight){
    block(g,x,y,w,weight);block(g,x,y+h-weight,w,weight);
    block(g,x,y,weight,h);block(g,x+w-weight,y,weight,h);
}
static void specimen_number(const grid_t *g,unsigned ordinal,int x,int y,int w,int h,int weight,uint8_t ink){
    draw_number(g->frame,ordinal,g->x+pn_press_scale(x,g->width),g->y+pn_press_scale(y,g->width),
                pn_press_scale(w,g->width),pn_press_scale(h,g->width),weight,ink);
}
static const char *const han_digits[]={"零","一","二","三","四","五","六","七","八","九"};
static void ordinal_text(unsigned ordinal,char *text,size_t size){
    if(ordinal<10)snprintf(text,size,"%s",han_digits[ordinal]);
    else if(ordinal<100)snprintf(text,size,"%s十%s",ordinal>=20?han_digits[ordinal/10]:"",ordinal%10?han_digits[ordinal%10]:"");
    else snprintf(text,size,"%u",ordinal);
}
static pn_status_t folio(pn_font_t *font,const grid_t *g,unsigned ordinal,int x,int y,int w,int h){
    char label[32],number[16];ordinal_text(ordinal,number,sizeof number);snprintf(label,sizeof label,"第%s章",number);
    int size=pn_press_scale(h,g->width);if(size<8)size=8;
    int saved=font->pixels;
    pn_status_t s=pn_font_size(font,size);
    if(s==PN_OK)s=pn_w_text_ex(font,g->frame,label,g->x+pn_press_scale(x,g->width),g->y+pn_press_scale(y+h,g->width),
                             pn_press_scale(w,g->width),PN_ALIGN_LEFT,3,false);
    pn_status_t restored=pn_font_size(font,saved);return s==PN_OK?restored:s;
}
static const ornament_t *art_plate(unsigned design,bool small){
    if(design==PN_CHAPTER_DRYBRUSH)return small?&drybrush_268:&drybrush_620;
    if(design==PN_CHAPTER_ENGRAVED_WAVE)return small?&engraving_268:&engraving_620;
    return small?&disc_268:&disc_620;
}
static void compact_plate(const grid_t *g,unsigned design){
    const ornament_t *o=art_plate(design,true);
    int room=pn_press_scale(73,g->width),w=pn_press_scale(335,g->width),h=w*o->height/o->width;
    if(h>room){h=room;w=h*o->width/o->height;}
    ink_strip(g->frame,o,0,o->width,g->x+g->width-pn_press_scale(12,g->width)-w,g->y+(room-h)/2,w,h);
}
// 保留起笔的宽度，题名下的低段随字宽伸缩，上扬的线条留在末字右侧。/ Preserve the entry stroke, stretch the low run beneath the title and turn upward beyond its last glyph.
static void underprint(const grid_t *g,unsigned design,int title_end){
    const ornament_t *o=art_plate(design,g->width<390);
    bool brush=design==PN_CHAPTER_DRYBRUSH;
    int first=o->width*14/100,bend=o->width*(brush?61:59)/100;
    int left=pn_press_scale(17,g->width),head=left+pn_press_scale(114,g->width);
    int turn=title_end+pn_press_scale(25,g->width),minimum=pn_press_scale(325,g->width);
    if(turn<minimum)turn=minimum;
    int tail=turn+pn_press_scale(329,g->width),limit=g->width-pn_press_scale(14,g->width);
    if(tail>limit)tail=limit;
    int y=g->y+pn_press_scale(brush?110:44,g->width),h=pn_press_scale(brush?120:226,g->width);
    ink_strip(g->frame,o,0,first,g->x+left,y,head-left,h);
    ink_strip(g->frame,o,first,bend-first,g->x+head,y,turn-head,h);
    ink_strip(g->frame,o,bend,o->width-bend,g->x+turn,y,tail-turn,h);
}
static pn_status_t art_opening(pn_font_t *font,const grid_t *g,unsigned design,pn_chapter_span_t title,bool numbered,unsigned ordinal){
    const pn_press_geometry_t *p=pn_press_geometry(design);
    int label=(title.left*1024+g->width/2)/g->width;
    if(design==PN_CHAPTER_OFFSET_DISC){
        const ornament_t *o=art_plate(design,g->width<390);
        int left=label-43;
        if(left<0)left=0;
        if(left>808)left=808;
        ink_strip(g->frame,o,0,o->width,g->x+pn_press_scale(left,g->width),g->y+pn_press_scale(9,g->width),
                  pn_press_scale(211,g->width),pn_press_scale(228,g->width));
        label=left+224;
        if(label+p->number_w>1024)label=left-p->number_w-12;
    }else{
        underprint(g,design,title.right);
    }
    return numbered?folio(font,g,ordinal,label,p->number_y,p->number_w,p->number_h):PN_OK;
}
static void fishtail(const grid_t *g,int center,int y){
    int h=pn_press_scale(17,g->width),half=pn_press_scale(22,g->width);
    for(int row=0;row<h;row++){
        int inset=half*row/h;
        pn_frame_rect(g->frame,g->x+pn_press_scale(center,g->width)-half+inset,g->y+pn_press_scale(y,g->width)+row,2*(half-inset),1,0);
    }
}
pn_status_t pn_chapter_press_draw(pn_font_t *font,pn_frame_t *frame,unsigned design,int x,int y,int width,int band,pn_chapter_span_t title,uint16_t mark,bool stacked){
    const pn_press_geometry_t *p=pn_press_geometry(design);
    if(!p || width<=0)return PN_OK;
    if(design>=PN_CHAPTER_OPEN_FRAME || design==PN_CHAPTER_FAULT || design==PN_CHAPTER_TICKET)
        return pn_chapter_graphic_draw(font,frame,design,x,y,width,title.right,mark,stacked);
    bool numbered=mark>=2 && mark!=PN_CHAPTER_PLAIN_START;
    if(pn_chapter_art_plate(design) && (mark&PN_CHAPTER_KEEP_NUMBER))numbered=false;
    unsigned ordinal=numbered?(unsigned)((mark&~PN_CHAPTER_KEEP_NUMBER)-2):0;
    grid_t g={frame,x,y,width};
    if(stacked){
        if(numbered){
            if(design==PN_CHAPTER_RIBBON){
                block(&g,0,2,120,69);specimen_number(&g,ordinal,11,10,96,51,24,15);
            }else{
                pn_status_t s=folio(font,&g,ordinal,0,0,215,49);if(s!=PN_OK)return s;
            }
        }
        grid_t margin={frame,x+width*2/3,y,width/2};
        switch(design){
            case PN_CHAPTER_RIDGE: ornament(&margin,145,36,&ridge_268,&ridge_620);break;
            case PN_CHAPTER_TIDE: ornament(&margin,90,17,&tide_268,&tide_620);break;
            case PN_CHAPTER_RAIN: ornament(&margin,382,10,&corner_eave_268,&corner_eave_620);break;
            case PN_CHAPTER_DRYBRUSH:case PN_CHAPTER_ENGRAVED_WAVE:case PN_CHAPTER_OFFSET_DISC:
                compact_plate(&g,design);break;
            case PN_CHAPTER_FISHTAIL: fishtail(&g,325,25);block(&g,355,32,300,2);break;
            case PN_CHAPTER_FOLIO: block(&g,220,30,420,3);block(&g,220,39,420,2);break;
            case PN_CHAPTER_SPINE: block(&g,218,5,3,60);block(&g,226,5,2,60);break;
            default: block(&g,numbered?220:0,45,98,3);break;
        }
        return PN_OK;
    }
    switch(design){
        case PN_CHAPTER_RIDGE:
            ornament(&g,602,100,&ridge_268,&ridge_620);break;
        case PN_CHAPTER_TIDE:
            ornament(&g,500,108,&tide_268,&tide_620);break;
        case PN_CHAPTER_RAIN:
            ornament(&g,716,36,&corner_eave_268,&corner_eave_620);break;
        case PN_CHAPTER_DRYBRUSH:case PN_CHAPTER_ENGRAVED_WAVE:case PN_CHAPTER_OFFSET_DISC:
            return art_opening(font,&g,design,title,numbered,ordinal);
        case PN_CHAPTER_FOLIO:
            block(&g,27,25,4,177);block(&g,36,25,2,177);block(&g,27,202,920,3);block(&g,36,210,911,2);break;
        case PN_CHAPTER_FISHTAIL:
            block(&g,32,31,441,2);block(&g,551,31,441,2);fishtail(&g,512,14);fishtail(&g,512,29);
            block(&g,390,210,244,2);
            if(numbered)return folio(font,&g,ordinal,445,40,275,37);
            return PN_OK;
        case PN_CHAPTER_SEAL:
            rule_box(&g,40,35,135,132,4);block(&g,47,42,121,118);
            block(&g,234,173,91,3);
            if(numbered && ordinal<=10){
                int saved=font->pixels,px=pn_press_scale(93,width);if(px<8)px=8;
                static const char *const seal_digits[]={"零","壹","贰","叁","肆","伍","陆","柒","捌","玖","拾"};
                const char *number=seal_digits[ordinal];
                pn_status_t s=pn_font_size(font,px);
                if(s==PN_OK)s=pn_w_text_ex(font,frame,number,x+pn_press_scale(48,width),y+pn_press_scale(135,width),
                                          pn_press_scale(119,width),PN_ALIGN_CENTER,15,true);
                pn_status_t restored=pn_font_size(font,saved);return s==PN_OK?restored:s;
            }
            if(numbered)specimen_number(&g,ordinal,59,64,96,67,14,15);
            return PN_OK;
        case PN_CHAPTER_SPINE:
            block(&g,152,18,3,166);block(&g,160,18,2,166);
            block(&g,29,48,92,2);block(&g,29,147,92,2);
            if(numbered)specimen_number(&g,ordinal,37,69,80,55,14,0);
            return PN_OK;
        case PN_CHAPTER_RIBBON:
            pn_frame_rect(frame,x,y,pn_chapter_reverse_width(design,width),band,0);
            if(numbered)specimen_number(&g,ordinal,p->number_x,p->number_y,p->number_w,p->number_h,34,15);
            return PN_OK;
        case PN_CHAPTER_DIAGONAL:
            if(numbered)specimen_number(&g,ordinal,720,16,245,186,38,0);
            // 在章号内部切出斜缝，底线顺势收尖。/ Carry a tapered underline into the diagonal cut through the number.
            pn_w_line(frame,x+pn_press_scale(712,width),y+pn_press_scale(165,width),x+pn_press_scale(979,width),y+pn_press_scale(75,width),width/150.0f,15);
            slash(&g,29,196,658,176);return PN_OK;
        case PN_CHAPTER_TYPEBLOCK:
            if(numbered && ordinal<100){
                int w=pn_press_scale(147,width),h=pn_press_scale(139,width);
                draw_digit(frame,ordinal/10,x+pn_press_scale(15,width),y+pn_press_scale(10,width),w,h,w*.38f,0);
                draw_digit(frame,ordinal%10,x+pn_press_scale(160,width),y+pn_press_scale(81,width),w,h,w*.38f,0);
            }else if(numbered)specimen_number(&g,ordinal,19,35,300,146,30,0);
            block(&g,381,34,579,10);return PN_OK;
        case PN_CHAPTER_AXIAL:
            block(&g,323,46,97,3);block(&g,604,46,97,3);
            if(numbered)specimen_number(&g,ordinal,454,17,116,59,13,0);
            return PN_OK;
        default:return PN_OK;
    }
    return numbered?folio(font,&g,ordinal,p->number_x,p->number_y,p->number_w+74,p->number_h):PN_OK;
}
pn_status_t pn_chapter_press_sample(pn_font_t *font,pn_frame_t *frame,const pn_style_t *style,int x,int y,int width,int px,int available,bool center,int *height){
    const pn_press_geometry_t *plate=pn_press_geometry(style->chapter_style);
    *height=0;
    bool proof=center || available<=160;
    if(proof){
        int maximum=(available-4)*1024/plate->height;
        if(width>maximum){x+=(width-maximum)/2;width=maximum;}
        if(width<32)return PN_OK;
    }
    if(!proof)px=pn_style_press_pixels(style,px);
    pn_status_t s=pn_font_size(font,px);
    int measured=0;
    if(s==PN_OK)s=pn_w_text_width(font,"山中来信",&measured);
    if(s==PN_OK && proof && measured>0){
        int fitted=px*pn_press_scale(plate->title_width,width)/measured;
        px=fitted<8?8:fitted>128?128:fitted;
        s=pn_font_size(font,px);
    }
    int ascent=0,descent=0;
    if(s==PN_OK)s=pn_font_vertical(font,&ascent,&descent);
    if(s!=PN_OK)return s;
    int line=ascent+descent;
    bool beside=proof || pn_chapter_inline(style->chapter_style,width,ascent);
    pn_chapter_insets_t box=pn_press_opening(plate,width,ascent,line,beside);
    bool stacked=!proof && (!beside || measured>width-box.left-box.right);
    int span=width-box.left-box.right;
    if(stacked){
        box=pn_press_opening(plate,width,ascent,line,false);span=width;
    }
    static const char *const first[]={"山中来信","山中来","山中","山"};
    static const char *const rest[]={"","信","来信","中来信"};
    unsigned split=0;
    for(;split<3;split++){s=pn_w_text_width(font,first[split],&measured);if(s!=PN_OK)return s;if(measured<=span)break;}
    int band=box.top+line+box.bottom;
    int used=band+(split?line:0);
    if(used>available)return PN_OK;
    if(center)y+=(available-used)/2;
    uint8_t alignment=pn_chapter_alignment(style->chapter_style,style->chapter_align);
    pn_align_t align=alignment==2?PN_ALIGN_CENTER:alignment==3?PN_ALIGN_RIGHT:PN_ALIGN_LEFT;
    int title_left=box.left+(align==PN_ALIGN_CENTER?(span-measured)/2:align==PN_ALIGN_RIGHT?span-measured:0);
    s=pn_chapter_press_draw(font,frame,style->chapter_style,x,y,width,band,(pn_chapter_span_t){title_left,title_left+measured},5,stacked);
    if(s!=PN_OK)return s;
    s=pn_w_text_slant_ex(font,frame,first[split],x+box.left,y+box.top+ascent,span,align,PN_UI_INK,style->chapter_bold,style->chapter_italic);
    if(s==PN_OK && !stacked && pn_chapter_reverse_width(style->chapter_style,width)>0){
        pn_frame_t reverse=*frame;int edge=x+pn_chapter_reverse_width(style->chapter_style,width);
        if(reverse.width>edge)reverse.width=edge;
        s=pn_w_text_slant_ex(font,&reverse,first[split],x+box.left,y+box.top+ascent,span,align,15,style->chapter_bold,style->chapter_italic);
    }
    if(s==PN_OK && split)s=pn_w_text_slant_ex(font,frame,rest[split],x,y+band+ascent,width,align,PN_UI_INK,style->chapter_bold,style->chapter_italic);
    if(s==PN_OK)*height=used;
    return s;
}
