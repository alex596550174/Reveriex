/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_font.h"
#include "pn_style.h"

typedef struct {
    const char *book_scope; ///< 单书预览标题，全局传空 / Book preview caption, NULL for global
    pn_font_t *body; ///< 预览借用的正文字体 / Borrowed body face for sample text
    pn_font_t *sample_fallback; ///< 样页的指定备用字体 / Selected fallback for the reading sample
    const char *bar_summary; ///< 当前状态栏摘要 / Active status bar summary
    const char *font_label; ///< 正文字体说明 / Body font description
    const char *notice; ///< 草稿操作反馈 / Draft action feedback
    int selected_command; ///< 当前键盘焦点命令，-1 为无 / Focused command or -1
} pn_typeset_panel_t;
/// 共用排版主面板，绘制预览、预设与双列控件。/ Draw preview, presets and the common two-column grid.
pn_status_t pn_typeset_panel_draw(pn_font_t *,pn_frame_t *,const pn_style_t *,const pn_typeset_panel_t *);
/// 返回对应的 PN_SETUI 命令或 -1。/ Return the matching PN_SETUI command or -1.
int pn_typeset_panel_hit(int x,int y);
/// 绘制排版预览中的阅读线。/ Draw a guide line in a typesetting preview.
void pn_typeset_preview_guide(pn_frame_t *,unsigned,unsigned,int,int,int,int,uint8_t,uint8_t,int,bool);

/// 取当前步进倍率，未指定时使用 ×1。/ Resolve the active multiplier, defaulting to x1.
int pn_margin_step_mult(uint8_t);
/// 选择 ×1/×5/×10（索引 0..2），再点已选项恢复 ×1。/ Select multiplier by index 0..2, tapping again restores x1.
uint8_t pn_margin_step_select(uint8_t current,unsigned choice);
/// 绘制带实际像素步长的倍率控件。/ Draw the multiplier selector and actual step in pixels.
pn_status_t pn_margin_step_bar(pn_font_t *,pn_frame_t *,int y,int base,uint8_t multiplier);
