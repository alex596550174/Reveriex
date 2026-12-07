/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_style_fonts.h"
#include "pn_widgets.h"
#include "pn_reading_rails.h"
#include "pn_chapter_art.h"
#include "pn_layout.h"

/// 排版坐标沿列向下，次轴向左 / Inline coordinates advance down, block coordinates left.
static inline int pn_flow_left(const pn_style_t *s){return pn_style_margin_left(s)+(s->vertical?pn_reading_rails(s,pn_status_bar_active()).left:0);}
static inline int pn_flow_top(const pn_style_t *s){return pn_style_body_top(s);}
static inline int pn_flow_physical_width(const pn_style_t *s){
    int width=pn_style_body_width(s);
    if(!s->vertical)return width;
    pn_reading_rails_t rails=pn_reading_rails(s,pn_status_bar_active());
    return width-rails.left-rails.right;
}
static inline int pn_flow_physical_height(const pn_style_t *s){return pn_style_body_height(s);}
static inline int pn_flow_inline(const pn_style_t *s){return s->vertical?pn_flow_physical_height(s):pn_style_body_width(s);}
static inline int pn_flow_block(const pn_style_t *s){return s->vertical?pn_flow_physical_width(s):pn_style_body_height(s);}
static inline pn_frame_t pn_flow_view(pn_frame_t *f,const pn_style_t *s){
    return (pn_frame_t){f->pixels+pn_flow_top(s)*f->stride+pn_flow_left(s)/2,pn_flow_physical_width(s),pn_flow_physical_height(s),f->stride};
}
/// 只借用版心外的安全留白，保留边缘两像素与状态栏。/ Borrow only safe margin outside the measure, keeping two pixels at the edge and clear of the status bar.
static inline int pn_flow_hanging_margin(const pn_style_t *s){
    int footer=0;
    if(s->vertical)pn_status_bar_insets(true,NULL,&footer);
    int margin=s->vertical?1216-pn_flow_top(s)-pn_flow_physical_height(s)-footer:pn_style_margin_right(s);
    return margin>2?margin-2:0;
}
static inline pn_frame_t pn_flow_punctuation_view(pn_frame_t view,bool vertical,int margin){
    if(vertical)view.height+=margin;
    else view.width+=margin;
    return view;
}
static inline void pn_flow_hit(const pn_style_t *s,int x,int y,int *u,int *v){
    x-=pn_flow_left(s);y-=pn_flow_top(s);*u=s->vertical?y:x;*v=s->vertical?pn_flow_physical_width(s)-1-x:y;
}
static inline void pn_flow_rect(pn_frame_t *f,bool vertical,int x,int y,int w,int h,uint8_t ink){
    if(vertical)pn_frame_rect(f,f->width-y-h,x,h,w,ink);else pn_frame_rect(f,x,y,w,h,ink);
}
static inline bool pn_vertical_full_cell(uint32_t cp){return (cp>=0x2000 && cp!=0x200b) || (cp>='0' && cp<='9');}
/// 沿实际书写轴测量标点轮廓，直排与实际绘制共享字形映射。/ Measure inline punctuation ink using the same glyph mapping as vertical painting.
pn_status_t pn_flow_punct_ink(pn_style_fonts_t *,unsigned,pn_font_chain_t *,unsigned,uint32_t,int,bool,bool,int,pn_punct_box_t *);
/// 绘制直排字格；相邻码点用于匹配括号字面宽度，页界传零。/ Paint a vertical cell using the adjacent codepoints to fit brackets. Pass zero at a page edge.
pn_status_t pn_vertical_glyph(pn_pool_t *,pn_style_fonts_t *,unsigned,pn_font_chain_t *,unsigned,pn_frame_t *,uint32_t,uint32_t,uint32_t,int,int,int,int,bool,bool,uint8_t ink,int reverse);
