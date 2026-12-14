/* SPDX-License-Identifier: Apache-2.0
 * 中文：覆盖区快照与反馈复用一次显示；不额外刷新状态行。
 * English: regional snapshot and feedback share one presentation, without an extra status-line refresh. */
#include "pn_reader_toolbar.h"
#include "pn_orientation.h"
#include <string.h>
pn_status_t pn_reader_toolbar_present_ex(pn_pool_t *pool,pn_font_t *font,pn_frame_t *frame,unsigned unavailable,const char *notice,const pn_toolbar_top_t *top_info,pn_reader_present_fn present,void *ctx){
    if(!pool || !font || !frame || !frame->pixels || !present)return PN_INVALID;
    bool land=(frame->width==1216 && frame->height==684 && frame->stride>=608);
    if(!land && (frame->width!=684 || frame->height!=1216 || frame->stride<342))return PN_INVALID;
    // 横屏底栏高度<=200px（单行8键），保证底部快照<=128 KiB不超应用池预算。
    // Landscape bottom sheet stays <=200 px tall (single 8-key row) so its backup snapshot stays <=128 KiB.
    const char *ble_status=top_info?top_info->ble_status:NULL;
    const char *shake_status=top_info?top_info->shake_status:NULL;
    int comic=top_info?top_info->comic:0;
    bool has_quick=(ble_status || shake_status || comic);
    const unsigned stride=land?608u:342u;
    const unsigned top=land?(has_quick?484u:550u)-8u:((has_quick?PN_TOOLBAR_QUICK_Y:PN_TOOLBAR_Y)-8u);
    const unsigned rows=(unsigned)frame->height-top;
    const unsigned head_rows=top_info?((land?86u:PN_TOOLBAR_TOP_H)+4u):0u;
    const size_t bytes=(size_t)stride*(rows+head_rows);
    uint8_t *saved=pn_alloc_tagged(pool,PN_MEM_FRAME,bytes);if(!saved)return PN_NO_MEMORY;
    for(unsigned y=0;y<rows;y++)memcpy(saved+(size_t)y*stride,frame->pixels+(size_t)(top+y)*frame->stride,stride);
    for(unsigned y=0;y<head_rows;y++)memcpy(saved+(size_t)(rows+y)*stride,frame->pixels+(size_t)y*frame->stride,stride);
    pn_status_t status=pn_reader_toolbar_switches(font,frame,unavailable,ble_status,shake_status,comic);
    if(status==PN_OK && top_info)status=pn_reader_toolbar_top_render(font,frame,top_info);
    if(status==PN_OK && notice && *notice){
        int original=font->pixels;status=pn_font_size(font,land?21:24);
        pn_frame_rect(frame,32,frame->height-(land?30:46),frame->width-64,land?30:46,15);
        if(status==PN_OK)status=pn_w_text(font,frame,notice,32,frame->height-(land?8:16),frame->width-64,PN_ALIGN_CENTER);
        pn_status_t restored=pn_font_size(font,original);if(status==PN_OK)status=restored;
    }
    if(status==PN_OK)status=present(ctx,frame,PN_REFRESH_GL16);
    for(unsigned y=0;y<rows;y++)memcpy(frame->pixels+(size_t)(top+y)*frame->stride,saved+(size_t)y*stride,stride);
    for(unsigned y=0;y<head_rows;y++)memcpy(frame->pixels+(size_t)y*frame->stride,saved+(size_t)(rows+y)*stride,stride);
    pn_free(saved);return status;
}
pn_status_t pn_reader_toolbar_present(pn_pool_t *pool,pn_font_t *font,pn_frame_t *frame,unsigned unavailable,const char *notice,pn_reader_present_fn present,void *ctx){
    return pn_reader_toolbar_present_ex(pool,font,frame,unavailable,notice,NULL,present,ctx);
}
