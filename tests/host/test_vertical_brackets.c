/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_vertical.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
    pn_pool_t pool;
    assert(pn_pool_init(&pool,1024*1024,NULL,NULL,NULL)==PN_OK);
    pn_text_source_t source=pn_font_builtin_source();
    pn_font_t font={0};
    assert(pn_font_open(&font,&pool,&source,44)==PN_OK);
    pn_font_chain_t chain={0};
    assert(pn_font_chain_init(&chain,&pool,&font,NULL)==PN_OK);
    pn_style_fonts_t styles={0};
    uint8_t pixels[160*160/2];
    pn_frame_t frame;
    assert(pn_frame_bind(&frame,pixels,sizeof pixels,160,160));
    const uint32_t marks[]={0x300a,0x300b,0x3008,0x3009,0xff08,0xff09,'(',')'};
    const int sizes[]={19,44,83};
    for(size_t size=0;size<sizeof sizes/sizeof *sizes;size++){
        int px=sizes[size],center=80;
        assert(pn_font_size(&font,px)==PN_OK);
        for(size_t i=0;i<sizeof marks/sizeof *marks;i++){
            pn_font_choice_t choice;
            assert(pn_font_chain_choose(&chain,marks[i],&choice)==PN_OK);
            int advance=(choice.advance_64+32)/64;
            // 开符取后字，闭符取前字；用不同宽度的两个汉字验证参考方向。/ Use two different Han widths to verify the inward neighbor on each side.
            const uint32_t previous=0x4e09,next=0x7ea2;
            int bounds[2][2];
            for(int mark=0;mark<=1;mark++){
                uint32_t cp=mark?marks[i]:(i%2?previous:next);
                pn_frame_clear(&frame,15);
                assert(pn_vertical_glyph(&pool,&styles,0,&chain,PN_FONT_FACE_BODY,&frame,
                    cp,previous,next,10,frame.width-center+px*3/8,advance,px,false,false,0,0)==PN_OK);
                int left=frame.width,right=-1;
                for(int y=0;y<frame.height;y++)for(int x=0;x<frame.width;x++){
                    if(pn_frame_get(&frame,x,y)==15)continue;
                    if(x<left)left=x;
                    if(x>right)right=x;
                }
                assert(left<=right);
                bounds[mark][0]=left;bounds[mark][1]=right;
            }
            assert(bounds[0][0]==bounds[1][0] && bounds[0][1]==bounds[1][1]);
        }
    }
    pn_font_chain_clear(&chain);
    pn_font_close(&font);
    assert(pool.used==0 && pool.live==0);
}
