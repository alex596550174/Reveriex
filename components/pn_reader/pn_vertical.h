/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_style_fonts.h"
#include "pn_widgets.h"
#include "pn_reading_rails.h"
#include "pn_chapter_art.h"
#include "pn_layout.h"
#include "pn_viewport.h"

/// 排版坐标沿列向下，次轴向左 / Inline coordinates advance down, block coordinates left.
static inline int pn_flow_left(const pn_style_t *s){pn_viewport_plan_t p;pn_viewport_plan_build(s,&p);return p.panes[0].x;}
static inline int pn_flow_top(const pn_style_t *s){pn_viewport_plan_t p;pn_viewport_plan_build(s,&p);return p.panes[0].y;}
static inline int pn_flow_physical_width(const pn_style_t *s){pn_viewport_plan_t p;pn_viewport_plan_build(s,&p);return p.panes[0].w;}
static inline int pn_flow_physical_height(const pn_style_t *s){pn_viewport_plan_t p;pn_viewport_plan_build(s,&p);return p.panes[0].h;}
static inline int pn_flow_inline(const pn_style_t *s){
    return s->vertical?pn_flow_physical_height(s):pn_flow_physical_width(s);
}
static inline int pn_flow_block(const pn_style_t *s){return s->vertical?pn_flow_physical_width(s):pn_flow_physical_height(s);}
static inline pn_frame_t pn_flow_view_rect(pn_frame_t *f,pn_pane_rect_t r){
    int x=r.x&~1;int w=r.w-(x-r.x);
    return (pn_frame_t){f->pixels+(size_t)r.y*f->stride+(size_t)x/2u,w,r.h,f->stride};
}
static inline pn_frame_t pn_flow_view(pn_frame_t *f,const pn_style_t *s){
    pn_viewport_plan_t p;pn_viewport_plan_build(s,&p);
    return pn_flow_view_rect(f,p.panes[0]);
}
static inline void pn_flow_hit_rect(bool vertical,pn_pane_rect_t r,int x,int y,int *u,int *v){
    x-=r.x;y-=r.y;*u=vertical?y:x;*v=vertical?r.w-1-x:y;
}
/// 只借用版心外的安全留白，保留边缘两像素与状态栏。/ Borrow only safe margin outside the measure, keeping two pixels at the edge and clear of the status bar.
static inline int pn_flow_hanging_margin(const pn_style_t *s){
    int footer=0;
    pn_viewport_plan_t p;pn_viewport_plan_build(s,&p);
    if(s->vertical)pn_status_bar_insets(s->hide_bars || pn_style_uses_side_rails(s),NULL,&footer);
    int margin=s->vertical?pn_ui_height()-p.body.y-p.body.h-footer:pn_ui_width()-p.body.x-p.body.w;
    if(!s->vertical && p.dual && margin>p.gutter_w/2)margin=p.gutter_w/2;
    return margin>2?margin-2:0;
}
static inline pn_frame_t pn_flow_punctuation_view(pn_frame_t view,bool vertical,int margin){
    if(vertical)view.height+=margin;
    else view.width+=margin;
    return view;
}
static inline void pn_flow_hit(const pn_style_t *s,int x,int y,int *u,int *v){
    pn_viewport_plan_t p;pn_viewport_plan_build(s,&p);
    pn_flow_hit_rect(s->vertical!=0u,p.panes[0],x,y,u,v);
}
static inline void pn_flow_rect(pn_frame_t *f,bool vertical,int x,int y,int w,int h,uint8_t ink){
    if(vertical)pn_frame_rect(f,f->width-y-h,x,h,w,ink);else pn_frame_rect(f,x,y,w,h,ink);
}
/// 竖排直立正向占满一格的 ASCII 字母与数字（0-9、A-Z、a-z）。/ ASCII digits and Latin letters that render upright and centered in a full vertical cell.
static inline bool pn_vertical_upright_ascii(uint32_t cp){return (cp>='0' && cp<='9') || (cp>='A' && cp<='Z') || (cp>='a' && cp<='z');}
static inline bool pn_vertical_full_cell(uint32_t cp){return !pn_font_codepoint_ignored(cp) && (cp>=0x2000 || pn_vertical_upright_ascii(cp));}
/// 沿实际书写轴测量标点轮廓，直排与实际绘制共享字形映射。/ Measure inline punctuation ink using the same glyph mapping as vertical painting.
pn_status_t pn_flow_punct_ink(pn_style_fonts_t *,unsigned,pn_font_chain_t *,unsigned,uint32_t,int,bool,bool,int,pn_punct_box_t *);
/// 绘制横排或竖排真缺字的空心方框，确保 TXT、EPUB 与测试视觉一致。
/// Draw the hollow missing-glyph box in horizontal or vertical flow so TXT, EPUB and tests match exactly.
static inline void pn_flow_missing_box(pn_frame_t *viewport,bool vertical,int inline_px,int baseline,int px,uint8_t ink){
    int size=px-4;if(size<6)size=6;
    int x=inline_px,y=baseline-px;
    if(vertical){
        y=inline_px+2;
        x=viewport->width-baseline-px/8+2;
    }
    pn_frame_rect(viewport,x,y,size,1,ink);
    pn_frame_rect(viewport,x,y+size,size,1,ink);
    pn_frame_rect(viewport,x,y,1,size,ink);
    pn_frame_rect(viewport,x+size,y,1,size,ink);
}
/// 绘制直排字格；相邻码点用于匹配括号字面宽度，页界传零。/ Paint a vertical cell using the adjacent codepoints to fit brackets. Pass zero at a page edge.
pn_status_t pn_vertical_glyph(pn_pool_t *,pn_style_fonts_t *,unsigned,pn_font_chain_t *,unsigned,pn_frame_t *,uint32_t,uint32_t,uint32_t,int,int,int,int,bool,bool,uint8_t ink,int reverse);
