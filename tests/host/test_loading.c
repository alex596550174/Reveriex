/* SPDX-License-Identifier: Apache-2.0 */
#include <assert.h>
#include <stdlib.h>
#include "pn_widgets.h"

int main(void){
    pn_pool_t pool;
    assert(pn_pool_init(&pool,1024*1024,NULL,NULL,NULL)==PN_OK);
    pn_font_t font={0};
    pn_text_source_t source=pn_font_builtin_source();
    assert(pn_font_open(&font,&pool,&source,28)==PN_OK);
    uint8_t *pixels=malloc(684u*1216u/2u);
    pn_frame_t frame;
    assert(pixels && pn_frame_bind(&frame,pixels,684u*1216u/2u,684,1216));
    pn_frame_clear(&frame,15);
    pn_frame_pixel(&frame,32,180,6);
    assert(pn_w_wait_status(&font,&frame,"Working","Please wait",75,380)==PN_OK);
    assert(font.pixels==28 && pn_frame_get(&frame,32,180)==6);
    assert(pn_frame_get(&frame,40,396)==15 && pn_frame_get(&frame,40,512)==15);
    assert(pn_w_wait_status(&font,&frame,"Working",NULL,101,380)==PN_INVALID);
    pn_font_close(&font);
    free(pixels);
    assert(pool.live==0);
    return 0;
}
