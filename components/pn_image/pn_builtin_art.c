/* SPDX-License-Identifier: Apache-2.0
 * 中文：原生压缩背景直接展开；封面借用Flash缩略图。 / English: expand native compressed backgrounds and borrow flash-backed cover views.
 */
#include "pn_builtin_art.h"
#include "pn_cancel.h"
#include <string.h>
extern const uint8_t pn_bookmark_art_packed[];
extern const size_t pn_bookmark_art_packed_size;
/// 受限PackBits直接展开到目标画布，逐行还原异或，无堆分配。 / Bounded PackBits expands into the destination with row XOR restoration and no heap allocation.
static pn_status_t draw(const uint8_t *data,size_t size,pn_frame_t *frame){
    if(!frame || !frame->pixels || frame->width!=684 || frame->height!=1216 || frame->stride!=342)return PN_INVALID;
    if(size<2 || data[0]>1)return PN_CORRUPT;
    size_t at=1,out=0,bytes=342u*1216u;
    while(at<size && out<bytes){
        unsigned c=data[at++];if(c==128)return PN_CORRUPT;
        size_t n=c<128?c+1u:257u-c;
        if(n>bytes-out || (c<128?n:1u)>size-at)return PN_CORRUPT;
        for(size_t i=0;i<n;i++){uint8_t value=data[at+(c<128?i:0)];if(data[0] && out>=342)value^=frame->pixels[out-342];frame->pixels[out++]=value;}
        at+=c<128?n:1u;
    }
    return out==bytes && at==size?PN_OK:PN_CORRUPT;
}
pn_status_t pn_bookmark_art_draw(pn_frame_t *frame){
    return draw(pn_bookmark_art_packed,pn_bookmark_art_packed_size,frame);
}
const char *pn_reading_background_name(unsigned index){
    return index<=PN_READING_BACKGROUND_LEGACY_MAX?"无":NULL;
}

pn_status_t pn_reading_background_rect(unsigned index,pn_frame_t *frame,int x,int y,int width,int height){
    if(index>PN_READING_BACKGROUND_LEGACY_MAX || !frame || !frame->pixels || x<0 || y<0 ||
       frame->width<1 || frame->width>4096 || frame->height<1 || frame->height>4096 ||
       frame->stride<((size_t)frame->width+1)/2 || width<1 || height<1 ||
       x>frame->width-width || y>frame->height-height)return PN_INVALID;
    pn_frame_rect(frame,x,y,width,height,15);
    return PN_OK;
}
pn_status_t pn_reading_background_region(unsigned index,pn_frame_t *frame,int y,int height){
    if(!frame || !frame->pixels || frame->width!=684 || frame->height!=1216 || frame->stride!=342 || y<0 || height<1 || y>1216-height)return PN_INVALID;
    return pn_reading_background_rect(index,frame,0,y,684,height);
}
pn_status_t pn_reading_background_draw(unsigned index,pn_frame_t *frame){
    if(!frame || !frame->pixels || frame->width!=684 || frame->height!=1216 || frame->stride!=342)return PN_INVALID;
    return pn_reading_background_rect(index,frame,0,0,684,1216);
}
pn_status_t pn_reading_background_region_margins(unsigned index,pn_frame_t *frame,int y,int height,int top,int bottom,int left,int right){
    if(!frame || !frame->pixels || frame->width!=684 || frame->height!=1216 || frame->stride!=342 || y<0 || height<1 || y>1216-height)return PN_INVALID;
    if(top<0 || bottom<0 || left<0 || right<0 || left+right>=684 || top+bottom>=1216)return PN_INVALID;
    return pn_reading_background_clip(index,frame,0,y,684,height,top,bottom,left,right);
}
pn_status_t pn_reading_background_clip(unsigned index,pn_frame_t *frame,int x,int y,int w,int h,int top,int bottom,int left,int right){
    if(!frame || !frame->pixels || frame->width!=684 || frame->height!=1216 || frame->stride!=342 ||
        x<0 || y<0 || w<1 || h<1 || w>684-x || h>1216-y || top<0 || bottom<0 || left<0 || right<0 ||
        top+bottom>=1216 || left+right>=684)return PN_INVALID;
    return pn_reading_background_rect(index,frame,x,y,w,h);
}
pn_status_t pn_reading_background_draw_margins(unsigned index,pn_frame_t *frame,int top,int bottom,int left,int right){
    if(!top && !bottom && !left && !right)return pn_reading_background_draw(index,frame);
    return pn_reading_background_region_margins(index,frame,0,1216,top,bottom,left,right);
}
