/* SPDX-License-Identifier: Apache-2.0
 * 中文：原生压缩背景直接展开；封面借用Flash缩略图。 / English: expand native compressed backgrounds and borrow flash-backed cover views.
 */
#include "pn_builtin_art.h"
#include "pn_cancel.h"
#include <string.h>
extern const uint8_t pn_boot_art_packed[],pn_bookmark_art_packed[],pn_default_cover_pixels[];
extern const size_t pn_boot_art_packed_size,pn_bookmark_art_packed_size,pn_default_cover_pixels_size;
extern const uint8_t pn_reading_art_packed[];
extern const uint32_t pn_reading_art_offsets[];
extern const size_t pn_reading_art_packed_size;
/// 受限PackBits直接展开到目标画布，逐行还原异或，无堆分配。 / Bounded PackBits expands into the destination with row XOR restoration and no heap allocation.
static pn_status_t draw(const uint8_t *data,size_t size,pn_frame_t *frame){
    if(!frame || !frame->pixels)return PN_INVALID;
    if(size<2 || data[0]>1)return PN_CORRUPT;
    if(frame->width==684 && frame->height==1216 && frame->stride==342){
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
    // 横屏1216×684：按高684等比居中展开已有竖屏品牌图，不新增Flash位图。
    // Landscape 1216x684: scale and center the existing portrait art to 684 px height with zero extra Flash bitmaps.
    if(frame->width!=1216 || frame->height!=684 || frame->stride!=608)return PN_INVALID;
    pn_frame_clear(frame,15);
    const int dw=384,dh=684,ox=(1216-dw)/2;
    size_t at=1;unsigned remaining=0;bool repeat=false;uint8_t value=0,row[342]={0};
    for(int sy=0;sy<1216;sy++){
        for(unsigned b=0;b<342;b++){
            if(!remaining){if(at>=size)return PN_CORRUPT;unsigned c=data[at++];if(c==128)return PN_CORRUPT;repeat=c>128;remaining=repeat?257u-c:c+1u;
                if(repeat){if(at>=size)return PN_CORRUPT;value=data[at++];}}
            if(!repeat){if(at>=size)return PN_CORRUPT;value=data[at++];}
            row[b]=(uint8_t)(value^(data[0]?row[b]:0));remaining--;
        }
        int first=(sy*dh+1215)/1216,last=((sy+1)*dh+1215)/1216;
        for(int dy=first;dy<last;dy++)for(int dx=0;dx<dw;dx++){
            unsigned sx=(unsigned)dx*684u/(unsigned)dw;
            pn_frame_pixel(frame,ox+dx,dy,(uint8_t)((row[sx/2]>>((sx&1u)*4u))&15u));
        }
    }
    return !remaining && at==size?PN_OK:PN_CORRUPT;
}
pn_status_t pn_boot_art_draw(pn_pool_t *pool,pn_frame_t *frame){
    (void)pool;return draw(pn_boot_art_packed,pn_boot_art_packed_size,frame);
}
pn_status_t pn_bookmark_art_draw(pn_frame_t *frame){
    return draw(pn_bookmark_art_packed,pn_bookmark_art_packed_size,frame);
}
pn_status_t pn_builtin_cover_frame(const char *name,pn_frame_t *frame){
    if(!name || !frame)return PN_INVALID;
    if(pn_default_cover_pixels_size!=2u*3600u)return PN_CORRUPT;
    uint32_t hash=2166136261u;
    for(const unsigned char *p=(const unsigned char *)name;*p;p++){hash^=*p;hash*=16777619u;}
    *frame=(pn_frame_t){(uint8_t *)pn_default_cover_pixels+(hash%2u)*3600u,72,100,36};return PN_OK;
}
const char *pn_reading_background_name(unsigned index){
    if(index>PN_READING_BACKGROUND_LEGACY_MAX)return NULL;
    index=pn_reading_background_resolve(index);
    return index==PN_READING_BACKGROUND_BAMBOO?"竹影轻风":index==PN_READING_BACKGROUND_PAPER?"纯色中":"无";
}
static pn_status_t reading_rect(unsigned index,pn_frame_t *frame,int x,int y,int width,int height,int clip_y,int clip_height,int clip_left,int clip_right){
    if(index>PN_READING_BACKGROUND_LEGACY_MAX || !frame || !frame->pixels || frame->width<1 || frame->width>4096 || frame->height<1 || frame->height>4096 || frame->stride<((size_t)frame->width+1)/2 || width<1 || height<1)return PN_INVALID;
    int first_x=clip_left>x?clip_left-x:0,last_x=clip_right<x+width?clip_right-x:width;
    if(first_x>=last_x)return PN_OK;
    index=pn_reading_background_resolve(index);
    if(!index){pn_frame_rect(frame,x+first_x,clip_y,last_x-first_x,clip_height,15);return PN_OK;}
    unsigned slot=index==PN_READING_BACKGROUND_BAMBOO?0u:1u;
    size_t start=pn_reading_art_offsets[slot],end=pn_reading_art_offsets[slot+1];
    if(start>=end || end>pn_reading_art_packed_size)return PN_CORRUPT;
    const uint8_t *data=pn_reading_art_packed+start;size_t size=end-start,at=1;unsigned remaining=0;bool repeat=false;uint8_t value=0,row[342]={0};
    if(size<2 || data[0]>1)return PN_CORRUPT;
    bool native=width==684 && height==1216 && !((x|first_x|last_x)&1);
    bool rotate90=width>height;
    int dy_begin=clip_y>y?clip_y-y:0,dy_end=clip_y+clip_height<y+height?clip_y+clip_height-y:height;
    if(dy_begin>=dy_end)return PN_OK;
    // 保留原生每个像素，仅用一行4bpp暂存；横屏目标（width>height）逆时针90°映射，保持1216×684原生1:1比例零拉伸失真。
    // Preserve every native pixel with one 4bpp row of scratch; landscape targets (width>height) rotate 90° CCW for 1:1 native 1216x684 aspect with zero stretching.
    for(int sy=0;sy<1216;sy++){
        if(!(sy&31)){pn_status_t s=pn_cancel_checkpoint();if(s!=PN_OK)return s;}
        for(unsigned b=0;b<342;b++){
            if(!remaining){if(at>=size)return PN_CORRUPT;unsigned control=data[at++];if(control==128)return PN_CORRUPT;repeat=control>128;remaining=repeat?257-control:control+1;
                if(repeat){if(at>=size)return PN_CORRUPT;value=data[at++];}}
            if(!repeat){if(at>=size)return PN_CORRUPT;value=data[at++];}
            row[b]=(uint8_t)(value^(data[0]?row[b]:0));remaining--;
        }
        if(native){if(y+sy>=clip_y && y+sy<clip_y+clip_height)memcpy(frame->pixels+(size_t)(y+sy)*frame->stride+(x+first_x)/2,row+first_x/2,(size_t)(last_x-first_x)/2);}
        else if(rotate90){
            int first_dx=(int)(((int64_t)sy*width+1215)/1216),last_dx=(int)(((int64_t)(sy+1)*width+1215)/1216);
            if(first_dx<first_x)first_dx=first_x;
            if(last_dx>last_x)last_dx=last_x;
            if(first_dx<last_dx){
                for(int dy=dy_begin;dy<dy_end;dy++){
                    unsigned sx=(unsigned)((int64_t)(height-1-dy)*684/height);
                    if(sx>=684u)sx=683u;
                    uint8_t shade=(uint8_t)((row[sx/2u]>>((sx&1u)*4u))&15u);
                    for(int dx=first_dx;dx<last_dx;dx++)pn_frame_pixel(frame,x+dx,y+dy,shade);
                }
            }
        }else{
            int first=(sy*height+1215)/1216,last=((sy+1)*height+1215)/1216;
            for(int dy=first;dy<last;dy++)if(y+dy>=clip_y && y+dy<clip_y+clip_height)for(int dx=first_x;dx<last_x;dx++){unsigned sx=(unsigned)dx*684u/(unsigned)width;pn_frame_pixel(frame,x+dx,y+dy,(uint8_t)((row[sx/2]>>((sx%2)*4))&15u));}
        }
    }
    return !remaining && at==size?PN_OK:PN_CORRUPT;
}

pn_status_t pn_reading_background_rect(unsigned index,pn_frame_t *frame,int x,int y,int width,int height){
    if(!frame || x<0 || y<0 || width<1 || height<1 || x>frame->width-width || y>frame->height-height)return PN_INVALID;
    return reading_rect(index,frame,x,y,width,height,y,height,x,x+width);
}
static bool valid_bg_frame(const pn_frame_t *f){
    return f && f->pixels && ((f->width==684 && f->height==1216 && f->stride==342) || (f->width==1216 && f->height==684 && f->stride==608));
}
pn_status_t pn_reading_background_region(unsigned index,pn_frame_t *frame,int y,int height){
    if(!valid_bg_frame(frame) || y<0 || height<1 || y>frame->height-height)return PN_INVALID;
    return reading_rect(index,frame,0,0,frame->width,frame->height,y,height,0,frame->width);
}
pn_status_t pn_reading_background_draw(unsigned index,pn_frame_t *frame){
    if(!valid_bg_frame(frame))return PN_INVALID;
    if(!index){pn_frame_clear(frame,15);return PN_OK;}
    return pn_reading_background_rect(index,frame,0,0,frame->width,frame->height);
}
pn_status_t pn_reading_background_region_margins(unsigned index,pn_frame_t *frame,int y,int height,int top,int bottom,int left,int right){
    if(!valid_bg_frame(frame) || y<0 || height<1 || y>frame->height-height)return PN_INVALID;
    return pn_reading_background_clip(index,frame,0,y,frame->width,height,top,bottom,left,right);
}
pn_status_t pn_reading_background_clip(unsigned index,pn_frame_t *frame,int x,int y,int w,int h,int top,int bottom,int left,int right){
    if(!valid_bg_frame(frame))return PN_INVALID;
    int fw=frame->width,fh=frame->height;
    if(x<0 || y<0 || w<1 || h<1 || w>fw-x || h>fh-y)return PN_INVALID;
    // 横屏下将竖屏保存的大上下背景边距按高度等比/夹紧适配，避免旧书单书配置在 684px 高度下触发 PN_INVALID。
    // Scale/clamp portrait-saved vertical background margins on 684 px landscape frames so legacy per-book styles never fail with PN_INVALID.
    if(fh==684 && (top<-fh || bottom<-fh || top>fh || bottom>fh || top+bottom>=fh)){
        top=top*fh/1216;
        bottom=bottom*fh/1216;
        if(top<-fh/2)top=-fh/2;
        if(bottom<-fh/2)bottom=-fh/2;
        if(top+bottom>=fh-32){
            int excess=top+bottom-(fh-32);
            top-=excess/2;
            bottom-=excess-excess/2;
        }
    }
    if(top < -fh || bottom < -fh || left < -fw || right < -fw ||
        top > fh || bottom > fh || left > fw || right > fw || top+bottom>=fh || left+right>=fw)return PN_INVALID;
    if(!top && !bottom && !left && !right)return reading_rect(index,frame,0,0,fw,fh,y,h,x,x+w);
    pn_frame_rect(frame,x,y,w,h,15);
    if(!pn_reading_background_resolve(index))return PN_OK;
    int cy0=y>top?y:top,cy1=y+h<fh-bottom?y+h:fh-bottom;
    if(cy1<=cy0)return PN_OK;
    // 先算完整目标矩形，再按屏内片段采样。/ Compute the whole target rectangle before sampling the visible clip.
    return reading_rect(index,frame,left,top,fw-left-right,fh-top-bottom,cy0,cy1-cy0,x,x+w);
}
pn_status_t pn_reading_background_draw_margins(unsigned index,pn_frame_t *frame,int top,int bottom,int left,int right){
    if(!valid_bg_frame(frame))return PN_INVALID;
    if(!top && !bottom && !left && !right)return pn_reading_background_draw(index,frame);
    return pn_reading_background_region_margins(index,frame,0,frame->height,top,bottom,left,right);
}
