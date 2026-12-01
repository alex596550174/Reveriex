/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_style.h"
#include "pn_widgets.h"

/// 标题装饰名称。/ Display name of a heading design.
const char *pn_chapter_name(unsigned design);
typedef struct {
    int left,right; ///< 相对正文栏的可见文字首尾，单位像素。/ Visible text edges relative to the column, in pixels.
} pn_chapter_span_t;
/// 这些装饰随实际题名定位。/ Position these marks from the measured title span.
static inline bool pn_chapter_uses_title_span(unsigned design){
    return pn_chapter_art_plate(design) || design==PN_CHAPTER_TICKET || design==PN_CHAPTER_OPEN_FRAME || design==PN_CHAPTER_SPLIT_REGISTER || design==PN_CHAPTER_DIAMOND_TAB;
}
/// 在指定行高内绘制章首，通栏长题名使用紧凑章号。/ Paint an opener inside its row, with a compact number for stacked titles.
pn_status_t pn_chapter_draw(pn_font_t *,pn_frame_t *,unsigned design,int x,int y,int width,int height,pn_chapter_span_t title,bool first,uint16_t mark,bool stacked);
/// 绘制可容纳的样本并返回占用高度，空间不足时为零。/ Paint the sample if it fits and report the occupied height, or zero.
pn_status_t pn_chapter_sample(pn_font_t *,pn_frame_t *,const pn_style_t *,int x,int y,int width,int px,int available_height,bool center_sample,int *height);
enum { PN_CHAPTER_PAGES=3 };
/// 根据保存的样式返回所属图选页。/ Find the gallery page containing a saved design.
unsigned pn_chapter_gallery_page(unsigned design);
/// 绘制章节样式选择页。/ Draw the chapter style gallery.
pn_status_t pn_chapter_gallery(pn_font_t *,pn_frame_t *,const pn_style_t *,unsigned page);
/// 返回样式编号、样式总数加目标页，或空白 -1。/ Return a design ID, a page offset by the design count, or -1 for empty space.
int pn_chapter_gallery_hit(int x,int y,unsigned page);
