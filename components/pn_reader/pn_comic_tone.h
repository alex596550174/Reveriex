// SPDX-License-Identifier: Apache-2.0
// 漫画预设和量化前色阶 / Comic presets and pre-quantization levels
#pragma once
#include "pn_style.h"
#include "pn_png.h"
static inline unsigned comic_preset(const pn_style_t *s){
    if(s->comic&PN_COMIC_ORIGINAL)return 0;
    return s->comic_tone>=3?4:s->comic_tone+1;
}
static inline void comic_values(const pn_style_t *s,int v[3]){
    static const int levels[][3]={{0,0,0},{2,2,0},{6,6,3},{3,7,1}};
    unsigned preset=comic_preset(s);
    if(preset<4){for(unsigned i=0;i<3;i++)v[i]=levels[preset][i];return;}
    int code=s->comic_tone-3;
    v[0]=code%11;v[1]=code/11%11;v[2]=code/121-5;
}
static inline void comic_custom(pn_style_t *s,const int v[3]){
    s->comic&=~PN_COMIC_ORIGINAL;
    s->comic_tone=(uint16_t)(3+v[0]+11*v[1]+121*(v[2]+5));
}
static inline void comic_map(const pn_style_t *s,pn_tone_t *t){
    int v[3];comic_values(s,v);
    *t=(pn_tone_t){.original=(s->comic&PN_COMIC_ORIGINAL)!=0};
    int low=v[0]*6,range=255-low-v[1]*6;
    for(int i=0;i<256;i++){
        int g=(i-low)*255/range;
        g=128+(g-128)*(10+v[2])/10;
        t->lut[i]=(uint8_t)(g<0?0:g>255?255:g);
    }
}
