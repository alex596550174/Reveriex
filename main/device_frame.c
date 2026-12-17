/*
 * SPDX-License-Identifier: Apache-2.0
 * 中文：板级旋转（270°竖屏 / 0°右手横屏 / 180°左手横屏）的半字节转换；不改波形或显示驱动。
 * English: paired-nibble conversion for board rotation (270 deg portrait / 0 deg landscape-R / 180 deg landscape-L) without changing waveforms or display drivers.
 */
#include "device_frame.h"
#include <string.h>
static int orient_w(pn_orientation_t o){return o==PN_ORIENT_PORTRAIT?684:1216;}
static int orient_h(pn_orientation_t o){return o==PN_ORIENT_PORTRAIT?1216:684;}
static inline uint8_t swap_nibbles(uint8_t v){return (uint8_t)((v>>4)|((v&15u)<<4));}
pn_status_t pn_device_follow_difference_orient(pn_orientation_t orient,const pn_follow_job_t *job,uint8_t *difference,size_t capacity,bool *lines,uint8_t *columns){
    if(!job || !difference || capacity<684u*1216u || !lines || !columns)return PN_INVALID;
    int lw=orient_w(orient),lh=orient_h(orient),direction;
    pn_status_t status=pn_follow_drive(job,lw-1,lh-1,&direction);if(status!=PN_OK)return status;
    memset(difference,0x88,684u*1216u);memset(lines,0,684u*sizeof *lines);memset(columns,0,608u);
    pn_follow_box_t b=job->box;
    // 32行冻结小块按板级行连续写，保留原计数并减少PSRAM跨行写与逐像素API调用。
    // Write a frozen 32-row tile in board-row order, preserving counts and reducing strided PSRAM stores and per-pixel API calls.
    for(int top=b.y;top<b.y+b.height;top+=32){int height=b.y+b.height-top;if(height>32)height=32;pn_follow_row_t rows[32];
        for(int y=0;y<height;y++){status=pn_follow_row(job,top+y,&rows[y]);if(status!=PN_OK)return status;}
        if(orient==PN_ORIENT_PORTRAIT){
            for(int x=b.x;x<b.x+b.width;x++){size_t row=(size_t)(683-x);uint8_t *output=difference+row*1216u+(size_t)top;
                for(int y=0;y<height;y++){int8_t state=rows[y].cells[x-rows[y].x];if(state==9 || state==-9)continue;output[y]=state>0?0x0f:0xf0;lines[row]=true;columns[(size_t)(top+y)/2u]=0xff;}}
        }else if(orient==PN_ORIENT_LANDSCAPE_R){
            for(int y=0;y<height;y++){size_t row=(size_t)(top+y);uint8_t *output=difference+row*1216u;
                for(int x=b.x;x<b.x+b.width;x++){int8_t state=rows[y].cells[x-rows[y].x];if(state==9 || state==-9)continue;output[x]=state>0?0x0f:0xf0;lines[row]=true;columns[(size_t)x/2u]=0xff;}}
        }else{
            for(int y=0;y<height;y++){size_t row=(size_t)(683-(top+y));uint8_t *output=difference+row*1216u;
                for(int x=b.x;x<b.x+b.width;x++){int8_t state=rows[y].cells[x-rows[y].x];if(state==9 || state==-9)continue;size_t px=(size_t)(1215-x);output[px]=state>0?0x0f:0xf0;lines[row]=true;columns[px/2u]=0xff;}}
        }
    }
    return PN_OK;
}
pn_status_t pn_device_follow_difference(const pn_follow_job_t *job,uint8_t *difference,size_t capacity,bool *lines,uint8_t *columns){
    return pn_device_follow_difference_orient(pn_ui_orientation(),job,difference,capacity,lines,columns);
}
static bool region_valid(pn_orientation_t orient,pn_feedback_box_t b,const pn_frame_t *f,const uint8_t *board,size_t capacity){
    int lw=orient_w(orient),lh=orient_h(orient);
    if(!board || capacity<684u*1216u/2u || !f || !f->pixels || b.x<0 || b.y<0 || b.width<1 || b.height<1 || b.width>lw-b.x || b.height>lh-b.y || f->width!=b.width || f->height!=b.height || f->stride<((size_t)b.width+1u)/2u || f->stride>SIZE_MAX/(size_t)b.height)return false;
    uintptr_t a=(uintptr_t)board,p=(uintptr_t)f->pixels;size_t local=f->stride*(size_t)b.height;
    return a<p?p-a>=684u*1216u/2u:a-p>=local;
}
static inline void phys_coord(pn_orientation_t orient,int lx,int ly,int *px,int *py){
    if(orient==PN_ORIENT_PORTRAIT){*px=ly;*py=683-lx;}
    else if(orient==PN_ORIENT_LANDSCAPE_R){*px=lx;*py=ly;}
    else{*px=1215-lx;*py=683-ly;}
}
pn_status_t pn_device_frame_extract_orient(pn_orientation_t orient,const uint8_t *source,size_t capacity,pn_feedback_box_t b,pn_frame_t *out){
    if(!region_valid(orient,b,out,source,capacity))return PN_INVALID;
    for(int y=0;y<b.height;y++)for(int x=0;x<b.width;x++){
        int px=0,py=0;phys_coord(orient,b.x+x,b.y+y,&px,&py);
        unsigned shift=((unsigned)px&1u)*4u;uint8_t byte=source[(size_t)py*608+(size_t)px/2u];
        pn_frame_pixel(out,x,y,(uint8_t)((byte>>shift)&15u));}
    return PN_OK;
}
pn_status_t pn_device_frame_extract(const uint8_t *source,size_t capacity,pn_feedback_box_t b,pn_frame_t *out){
    return pn_device_frame_extract_orient(pn_ui_orientation(),source,capacity,b,out);
}
pn_status_t pn_device_frame_patch_orient(pn_orientation_t orient,const pn_frame_t *source,pn_feedback_box_t b,uint8_t *out,size_t capacity){
    if(!region_valid(orient,b,source,out,capacity))return PN_INVALID;
    for(int y=0;y<b.height;y++)for(int x=0;x<b.width;x++){
        int px=0,py=0;phys_coord(orient,b.x+x,b.y+y,&px,&py);
        unsigned shift=((unsigned)px&1u)*4u;uint8_t *byte=out+(size_t)py*608+(size_t)px/2u;
        *byte=(uint8_t)((*byte&~(15u<<shift))|((unsigned)pn_frame_get(source,x,y)<<shift));}
    return PN_OK;
}
pn_status_t pn_device_frame_patch(const pn_frame_t *source,pn_feedback_box_t b,uint8_t *out,size_t capacity){
    return pn_device_frame_patch_orient(pn_ui_orientation(),source,b,out,capacity);
}
/// 交换两个字中的半字节组，保持每个4位灰阶完整。/ Swap nibble groups between words, preserving each complete four-bit gray.
static inline void transpose_group(uint32_t *a,uint32_t *b,unsigned shift,uint32_t mask){
    uint32_t moved=((*a>>shift)^*b)&mask;*a^=moved<<shift;*b^=moved;
}
/// 只有完整2字节对齐的板级位置调用；memcpy保留别名规则。/ Call only for fully two-byte-aligned board positions; memcpy preserves aliasing rules.
static inline void board_half(uint8_t *destination,uint16_t word){
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    word=__builtin_bswap16(word);
#endif
#if defined(__GNUC__)
    destination=__builtin_assume_aligned(destination,2);
#endif
    memcpy(destination,&word,sizeof word);
}
/// 独立栈帧保留原兼容路，避免快路的寄存器压力拖慢奇地址输出。/ Keep the original compatibility path in a separate frame so fast-path register pressure cannot slow odd-address output.
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static pn_status_t copy_byte_tiles(const pn_frame_t *source,uint8_t *destination){
    uint8_t tile[32][16];
    for(int y=0;y<1216;y+=32)for(int x=0;x<684;x+=32){
        int columns=684-x<32?684-x:32;
        for(int row=0;row<32;row++)memcpy(tile[row],source->pixels+(size_t)(y+row)*source->stride+x/2,(size_t)columns/2);
        for(int pair=0;pair<columns/2;pair++){
            uint8_t *even=destination+(size_t)(683-x-2*pair)*608+y/2,*odd=even-608;
            for(int row=0;row<32;row+=2){uint8_t a=tile[row][pair],b=tile[row+1][pair];
                even[row/2]=(uint8_t)((a&15)|((b&15)<<4));odd[row/2]=(uint8_t)((a>>4)|(b&240));}
        }
    }
    return PN_OK;
}
/// 8行×4列成对转置后一次32位写，目标偏移按8行对齐，减少一半存储指令。/ Transpose eight rows by four columns and write one 32-bit word; the offset is aligned for eight rows, halving stores.
static inline void board_word(uint8_t *dst,uint16_t low,uint16_t high){
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    uint32_t word=((uint32_t)__builtin_bswap16(low)<<16)|__builtin_bswap16(high);
#else
    uint32_t word=(uint32_t)low|((uint32_t)high<<16);
#endif
#if defined(__GNUC__)
    dst=__builtin_assume_aligned(dst,4);
#endif
    memcpy(dst,&word,sizeof word);
}
/// 独立快路：八行一块，四个32位连续写；仅目标4字节对齐时调用。/ Fast path: eight-row blocks with four contiguous 32-bit writes, only for four-byte-aligned destinations.
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static pn_status_t copy_quad_tiles(const pn_frame_t *source,uint8_t *destination){
    uint16_t tile[32][8];
    for(int y=0;y<1216;y+=32)for(int x=0;x<684;x+=32){
        int columns=684-x<32?684-x:32;
        for(int row=0;row<32;row++)memcpy(tile[row],source->pixels+(size_t)(y+row)*source->stride+x/2,(size_t)columns/2);
        for(int column=0;column<columns;column+=4)for(int row=0;row<32;row+=8){
            uint32_t a=tile[row][column/4],b=tile[row+1][column/4],c=tile[row+2][column/4],d=tile[row+3][column/4];
            uint32_t e=tile[row+4][column/4],f=tile[row+5][column/4],g=tile[row+6][column/4],h=tile[row+7][column/4];
            transpose_group(&a,&b,4,0x0f0fu);transpose_group(&c,&d,4,0x0f0fu);
            transpose_group(&e,&f,4,0x0f0fu);transpose_group(&g,&h,4,0x0f0fu);
            transpose_group(&a,&c,8,0x00ffu);transpose_group(&b,&d,8,0x00ffu);
            transpose_group(&e,&g,8,0x00ffu);transpose_group(&f,&h,8,0x00ffu);
            uint8_t *out=destination+(size_t)(683-x-column)*608+(y+row)/2;
            board_word(out,(uint16_t)a,(uint16_t)e);board_word(out-608,(uint16_t)b,(uint16_t)f);
            board_word(out-1216,(uint16_t)c,(uint16_t)g);board_word(out-1824,(uint16_t)d,(uint16_t)h);
        }
    }
    return PN_OK;
}
/// 独立快路只接收2字节对齐目标，不与兼容路同时持有512B块。/ The separate fast path accepts only two-byte-aligned targets, without keeping a 512-byte tile alongside the compatibility path.
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static pn_status_t copy_half_tiles(const pn_frame_t *source,uint8_t *destination){
    // 512B小块先连续读，再连续写；避免每像素跨整帧访问PSRAM。/ Read a contiguous 512B tile before contiguous writes, avoiding frame-wide PSRAM strides per pixel.
    uint16_t tile[32][8];
    for(int y=0;y<1216;y+=32)for(int x=0;x<684;x+=32){
        int columns=684-x<32?684-x:32;
        for(int row=0;row<32;row++)memcpy(tile[row],source->pixels+(size_t)(y+row)*source->stride+x/2,(size_t)columns/2);
        // 四列×四行转为四次16位连续写；仅用四个字，避免八列转置的临时数组与寄存器压力。
        // Turn four columns by four rows into four contiguous 16-bit writes, using four words to avoid an eight-column temporary array and register pressure.
        for(int column=0;column<columns;column+=4)for(int row=0;row<32;row+=4){
            uint32_t a=tile[row][column/4],b=tile[row+1][column/4],c=tile[row+2][column/4],d=tile[row+3][column/4];
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
            a=__builtin_bswap16((uint16_t)a);b=__builtin_bswap16((uint16_t)b);c=__builtin_bswap16((uint16_t)c);d=__builtin_bswap16((uint16_t)d);
#endif
            transpose_group(&a,&b,4,0x0f0fu);transpose_group(&c,&d,4,0x0f0fu);
            transpose_group(&a,&c,8,0x00ffu);transpose_group(&b,&d,8,0x00ffu);
            uint8_t *out=destination+(size_t)(683-x-column)*608+(y+row)/2;
            board_half(out,(uint16_t)a);board_half(out-608,(uint16_t)b);board_half(out-1216,(uint16_t)c);board_half(out-1824,(uint16_t)d);
        }
    }
    return PN_OK;
}
pn_status_t pn_device_frame_copy_orient(pn_orientation_t orient,const pn_frame_t *source,uint8_t *destination,size_t capacity){
    int lw=orient_w(orient),lh=orient_h(orient);size_t min_stride=(size_t)lw/2u;
    if(!source || !source->pixels || source->width!=lw || source->height!=lh || source->stride<min_stride || !destination || capacity<684u*1216u/2u || source->pixels==destination)return PN_INVALID;
    if(orient==PN_ORIENT_LANDSCAPE_R){
        // 右手横屏（0°）：逻辑与物理逐字节同序，零旋转直接拷贝。/ Right-hand landscape (0 deg): logical matches physical byte-for-byte, direct copy with zero rotation.
        if(source->stride==608u)memcpy(destination,source->pixels,684u*608u);
        else for(int y=0;y<684;y++)memcpy(destination+(size_t)y*608u,source->pixels+(size_t)y*source->stride,608u);
        return PN_OK;
    }
    if(orient==PN_ORIENT_LANDSCAPE_L){
        // 左手横屏（180°）：行倒序 + 行内字节倒序 + 4bpp高低半字节互换。/ Left-hand landscape (180 deg): reverse rows, reverse bytes, and swap 4bpp nibbles.
        for(int y=0;y<684;y++){
            const uint8_t *src=source->pixels+(size_t)y*source->stride;
            uint8_t *dst=destination+(size_t)(683-y)*608u;
            for(int i=0;i<608;i++)dst[607-i]=swap_nibbles(src[i]);
        }
        return PN_OK;
    }
    if((uintptr_t)destination&1u)return copy_byte_tiles(source,destination);
    if(!((uintptr_t)destination&3u))return copy_quad_tiles(source,destination);
    return copy_half_tiles(source,destination);
}
pn_status_t pn_device_frame_copy(const pn_frame_t *source,uint8_t *destination,size_t capacity){
    return pn_device_frame_copy_orient(pn_ui_orientation(),source,destination,capacity);
}
// 竖屏：板级行py对应逻辑列683-py，字节b对应逻辑行2b/2b+1；横屏：板级行py直接/倒序对应逻辑行y。
// Portrait: board row py maps to logical column 683-py; landscape: board row py maps directly or inverted to logical row y.
pn_status_t pn_device_frame_dirty_mask_orient(pn_orientation_t orient,const uint8_t *target,const uint8_t *shown,size_t capacity,int margin,pn_device_box_t *box,uint8_t *rows,size_t row_bytes){
    if(!target || !shown || !box || capacity<684u*1216u/2u || margin<0 || (rows && row_bytes<PN_DEVICE_ROW_MASK_BYTES))return PN_INVALID;
    if(rows)memset(rows,0,row_bytes);
    int first_row=-1,last_row=-1,left=608,right=-1;
    for(int py=0;py<684;py++){
        const uint8_t *now=target+(size_t)py*608,*was=shown+(size_t)py*608;
        if(!memcmp(now,was,608))continue;
        if(rows)rows[(unsigned)py>>3]|=(uint8_t)(1u<<(py&7));
        if(first_row<0)first_row=py;
        last_row=py;
        // Only pixels outside the accumulated bounds can widen the update.
        // Compare blocks first so narrow UI changes do not rescan long blank margins byte by byte.
        if(left && (left==608 || memcmp(now,was,(size_t)left))){
            int l=0;
            while(l+16<=left && !memcmp(now+l,was+l,16))l+=16;
            while(l<left && now[l]==was[l])l++;
            left=l;
        }
        if(right<607 && (right<0 || memcmp(now+right+1,was+right+1,(size_t)(607-right)))){
            int r=607;
            while(r-15>right && !memcmp(now+r-15,was+r-15,16))r-=16;
            while(r>right && now[r]==was[r])r--;
            right=r;
        }
    }
    if(first_row<0){*box=(pn_device_box_t){0};return PN_OK;}
    int lw=orient_w(orient),lh=orient_h(orient),x0,x1,y0,y1;
    if(orient==PN_ORIENT_PORTRAIT){
        x0=683-last_row-margin;x1=683-first_row+1+margin;y0=left*2-margin;y1=(right+1)*2+margin;
    }else if(orient==PN_ORIENT_LANDSCAPE_R){
        x0=left*2-margin;x1=(right+1)*2+margin;y0=first_row-margin;y1=last_row+1+margin;
    }else{
        x0=1216-(right+1)*2-margin;x1=1216-left*2+margin;y0=683-last_row-margin;y1=683-first_row+1+margin;
    }
    if(x0<0)x0=0;
    if(y0<0)y0=0;
    if(x1>lw)x1=lw;
    if(y1>lh)y1=lh;
    *box=(pn_device_box_t){.x=x0,.y=y0,.width=x1-x0,.height=y1-y0};return PN_OK;
}
pn_status_t pn_device_frame_dirty_mask(const uint8_t *target,const uint8_t *shown,size_t capacity,int margin,pn_device_box_t *box,uint8_t *rows,size_t row_bytes){
    return pn_device_frame_dirty_mask_orient(pn_ui_orientation(),target,shown,capacity,margin,box,rows,row_bytes);
}
pn_status_t pn_device_frame_dirty(const uint8_t *target,const uint8_t *shown,size_t capacity,int margin,pn_device_box_t *box){
    return pn_device_frame_dirty_mask(target,shown,capacity,margin,box,NULL,0);
}
pn_status_t pn_device_frame_restore_orient(pn_orientation_t orient,const uint8_t *source,size_t capacity,pn_frame_t *destination){
    int lw=orient_w(orient),lh=orient_h(orient);size_t min_stride=(size_t)lw/2u;
    if(!source || capacity<684u*1216u/2u || !destination || !destination->pixels || destination->width!=lw || destination->height!=lh || destination->stride<min_stride || destination->pixels==source)return PN_INVALID;
    if(orient==PN_ORIENT_LANDSCAPE_R){
        if(destination->stride==608u)memcpy(destination->pixels,source,684u*608u);
        else for(int y=0;y<684;y++)memcpy(destination->pixels+(size_t)y*destination->stride,source+(size_t)y*608u,608u);
        return PN_OK;
    }
    if(orient==PN_ORIENT_LANDSCAPE_L){
        for(int y=0;y<684;y++){
            const uint8_t *src=source+(size_t)(683-y)*608u;
            uint8_t *dst=destination->pixels+(size_t)y*destination->stride;
            for(int i=0;i<608;i++)dst[i]=swap_nibbles(src[607-i]);
        }
        return PN_OK;
    }
    // 先连续读每个板级行的16字节（32逻辑行），再连续写逻辑行。/ Read 16 contiguous bytes (32 logical rows) per board row, then write logical rows contiguously.
    uint8_t tile[32][16];
    for(int y=0;y<1216;y+=32)for(int x=0;x<684;x+=32){
        int columns=684-x<32?684-x:32;
        for(int column=0;column<columns;column++)memcpy(tile[column],source+(size_t)(683-x-column)*608+y/2,16);
        for(int row=0;row<32;row++){uint8_t *out=destination->pixels+(size_t)(y+row)*destination->stride+x/2;unsigned shift=(row&1)?4u:0u;
            for(int pair=0;pair<columns/2;pair++)out[pair]=(uint8_t)(((tile[2*pair][row/2]>>shift)&15u)|(((tile[2*pair+1][row/2]>>shift)&15u)<<4));}
    }
    return PN_OK;
}
pn_status_t pn_device_frame_restore(const uint8_t *source,size_t capacity,pn_frame_t *destination){
    return pn_device_frame_restore_orient(pn_ui_orientation(),source,capacity,destination);
}
