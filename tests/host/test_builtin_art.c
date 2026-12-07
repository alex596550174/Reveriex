/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_builtin_art.h"
#include "pn_brand_image.h"
#include "pn_font.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

int main(void){
    const size_t bytes=342u*1216u;
    uint8_t *pixels=malloc(bytes);
    pn_frame_t frame;
    assert(pixels && pn_frame_bind(&frame,pixels,bytes,684,1216));
    assert(pn_bookmark_art_draw(&frame)==PN_OK);
    bool nonwhite=false;
    for(size_t i=0;i<bytes;i++)nonwhite|=pixels[i]!=255;
    assert(nonwhite);
    assert(pn_brand_image_render(&frame)==PN_OK);
    for(size_t i=0;i<bytes;i++)assert(pixels[i]==255);
    assert(PN_READING_BACKGROUND_COUNT==0 && pn_reading_background_id(0)==0 &&
           pn_reading_background_id(1)>PN_READING_BACKGROUND_LEGACY_MAX);
    for(unsigned paper=0;paper<=PN_READING_BACKGROUND_LEGACY_MAX;paper++){
        assert(!strcmp(pn_reading_background_name(paper),"无"));
        assert(pn_reading_background_resolve(paper)==PN_READING_BACKGROUND_NONE);
        pn_frame_clear(&frame,5);
        assert(pn_reading_background_draw(paper,&frame)==PN_OK);
        for(size_t i=0;i<bytes;i++)assert(pixels[i]==255);
        pn_frame_clear(&frame,5);
        assert(pn_reading_background_region(paper,&frame,0,32)==PN_OK);
        assert(pn_frame_get(&frame,0,31)==15 && pn_frame_get(&frame,0,32)==5);
    }
    assert(pn_reading_background_draw(9,&frame)==PN_INVALID);
    assert(pn_reading_background_resolve(PN_READING_BACKGROUND_EXTERNAL)==PN_READING_BACKGROUND_EXTERNAL);

    pn_pool_t pool;
    assert(pn_pool_init(&pool,1024*1024,NULL,NULL,NULL)==PN_OK);
    pn_font_t font={0};
    pn_text_source_t source=pn_font_builtin_source();
    assert(pn_font_open(&font,&pool,&source,28)==PN_OK);
    pn_frame_clear(&frame,15);
    assert(pn_font_missing_cover(&font,&frame,"《黄碧云作品集》",31,90,194,277)==PN_OK);
    assert(pn_font_missing_cover(&font,&frame,"黄昏",301,90,194,277)==PN_OK);
    bool mark=false,initial=false;
    for(int y=0;y<277;y++)for(int x=0;x<194;x++){
        uint8_t pixel=pn_frame_get(&frame,31+x,90+y);
        assert(pixel==pn_frame_get(&frame,301+x,90+y));
        if(y<40)mark|=pixel<15;
        if(y>160)initial|=pixel<15;
    }
    assert(mark && initial && pn_frame_get(&frame,225,366)==15 && font.pixels==28);
    pn_font_close(&font);
    assert(pool.live==0);
    free(pixels);
    return 0;
}
