/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_vertical.h"
#include <string.h>
#include <stdio.h>

static uint32_t punctuation(uint32_t c){
    switch(c){
        case 0x201c:return 0xfe41;case 0x201d:return 0xfe42;
        case 0x2018:return 0xfe43;case 0x2019:return 0xfe44;
        case 0xff08:return 0xfe35;case 0xff09:return 0xfe36;
        case 0x300a:return 0xfe3d;case 0x300b:return 0xfe3e;
        case 0x300c:return 0xfe41;case 0x300d:return 0xfe42;
        case 0x300e:return 0xfe43;case 0x300f:return 0xfe44;
        case 0x2026:return 0xfe19;case 0x2014:return 0xfe31;
        case 0xff0c:return 0xfe10;case 0x3001:return 0xfe11;case 0x3002:return 0xfe12;
        case 0xff1a:return 0xfe13;case 0xff1b:return 0xfe14;
        default:return c;
    }
}
static void paste_clockwise(pn_frame_t *dst,const pn_frame_t *tile,int x,int y,uint8_t ink,int reverse){
    for(int j=0;j<tile->height;j++)for(int i=0;i<tile->width;i++){
        unsigned shade=pn_frame_get(tile,i,j);if(shade==15)continue;
        int dx=x+tile->height-1-j,dy=y+i;
        unsigned old=pn_frame_get(dst,dx,dy);
        unsigned target=dy<reverse?15:ink;
        pn_frame_pixel(dst,dx,dy,(uint8_t)((old*shade+target*(15-shade)+7)/15));
    }
}
pn_status_t pn_vertical_glyph(pn_pool_t *pool,pn_style_fonts_t *styles,unsigned role,pn_font_chain_t *chain,unsigned face,pn_frame_t *view,uint32_t cp,int u,int baseline,int advance,int px,bool italic,bool prepared,uint8_t ink,int reverse){
    int center=view->width-baseline+px*3/8;
    if(cp==32 || cp==0x3000)return PN_OK;
    if(role!=0 && cp>=33 && cp<127 && !(cp>='0' && cp<='9')){
        int h=px+px/2,w=advance+px/3+2;if(w<2)w=2;
        size_t bytes=(size_t)((w+1)/2)*h;
        uint8_t *data=pn_alloc_tagged(pool,PN_MEM_LAYOUT,bytes);if(!data)return PN_NO_MEMORY;
        pn_frame_t tile={data,w,h,(size_t)(w+1)/2};pn_frame_clear(&tile,15);
        pn_status_t s=pn_style_fonts_draw(styles,role,chain,face,&tile,cp,0,px,italic,prepared,0,0);
        if(s==PN_OK)paste_clockwise(view,&tile,center-h/2,u,ink,reverse);
        pn_free(data);return s;
    }
    uint32_t mapped=punctuation(cp);int x=center-px/2,y=u+px*7/8;
    if((cp>='0' && cp<='9') || (role==0 && cp<127)){
        pn_font_choice_t digit;
        if(pn_style_fonts_choose(styles,role,chain,face,cp,&digit)==PN_OK)x+=(px-(digit.advance_64+32)/64)/2;
    }
    pn_status_t s=pn_style_fonts_draw(styles,role,chain,face,view,mapped,x*64,y,italic,prepared,ink,0);
    if(s==PN_EMPTY && mapped!=cp){mapped=cp;s=pn_style_fonts_draw(styles,role,chain,face,view,cp,x*64,y,italic,prepared,ink,0);}
    if(s==PN_OK && reverse>u-px){
        pn_frame_t knockout=*view;if(knockout.height>reverse)knockout.height=reverse;
        if(knockout.height>0)s=pn_style_fonts_draw(styles,role,chain,face,&knockout,mapped,x*64,y,italic,prepared,15,0);
    }
    return s;
}
