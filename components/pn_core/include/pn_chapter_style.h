/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define PN_CHAPTER_RAIL_WIDTH 6 ///< 章节标题左竖线宽度（像素） / Chapter heading rule width in pixels
#define PN_CHAPTER_RAIL_PAD 18 ///< 竖线样式预留的像素宽度 / Left gutter for the chapter rule in pixels

/// 章节样式的持久编号。前两项兼容原有设置。/ Persistent heading designs; the first two retain their original IDs.
typedef enum {
    PN_CHAPTER_ORIGINAL, PN_CHAPTER_RAIL, PN_CHAPTER_DIAGONAL, PN_CHAPTER_FOLIO,
    PN_CHAPTER_TICKET, PN_CHAPTER_RIBBON, PN_CHAPTER_SEAL, PN_CHAPTER_DRYBRUSH,
    PN_CHAPTER_RIDGE, PN_CHAPTER_TIDE, PN_CHAPTER_ENGRAVED_WAVE, PN_CHAPTER_FISHTAIL,
    PN_CHAPTER_RAIN, PN_CHAPTER_OFFSET_DISC, PN_CHAPTER_FAULT, PN_CHAPTER_SPINE, PN_CHAPTER_AXIAL, PN_CHAPTER_TYPEBLOCK,
    PN_CHAPTER_OPEN_FRAME, PN_CHAPTER_RISING_SLASH, PN_CHAPTER_RAISED_LABEL, PN_CHAPTER_ARROW_BAND,
    PN_CHAPTER_CROSS_RULE, PN_CHAPTER_SPLIT_REGISTER, PN_CHAPTER_ROUND_BADGE, PN_CHAPTER_DIAMOND_TAB,
    PN_CHAPTER_STYLE_COUNT
} pn_chapter_style_t;

typedef struct {
    int left,right,top,bottom; ///< 与装饰分开的正文留白 / Insets reserved for ornament strokes
    bool split; ///< TXT 章号与同行副标题分行 / Put a TXT chapter marker and subtitle on separate lines
} pn_chapter_insets_t;
/// 首个源字符存章号加二，余下前缀为一，未编号章首为最大值。/ The opener carries ordinal + 2; suffix and unnumbered start have distinct sentinels.
enum { PN_CHAPTER_PREFIX=1, PN_CHAPTER_KEEP_NUMBER=0x4000, PN_CHAPTER_PLAIN_START=UINT16_MAX };
static inline bool pn_chapter_hidden(uint16_t mark){return mark>0 && mark<PN_CHAPTER_KEEP_NUMBER;}
typedef struct {
    uint16_t height,left,right,title_top,title_bottom,title_width; ///< 1024 像素母版的题名区域 / Title coordinates on the 1024-pixel master
    uint16_t number_x,number_y,number_w,number_h; ///< 真实章号的字面范围 / Ink box of the live chapter number
} pn_press_geometry_t;
/// 章号与题名的光学网格，以一栏 1024 单位计。/ Optical number and title grids in 1024 units per column.
static inline const pn_press_geometry_t *pn_press_geometry(unsigned design){
    static const pn_press_geometry_t plates[PN_CHAPTER_STYLE_COUNT]={
        [PN_CHAPTER_DIAGONAL] ={239,28,650,92,172,382,720,22,248,191},
        [PN_CHAPTER_FOLIO]    ={245,95,872,87,165,351,83,18,130,40},
        [PN_CHAPTER_TICKET]   ={207,97,881,75,153,365,74,10,104,61},
        [PN_CHAPTER_RIBBON]   ={232,190,960,87,167,397,26,22,103,53},
        [PN_CHAPTER_SEAL]     ={226,235,934,65,151,358,66,64,85,73},
        [PN_CHAPTER_DRYBRUSH]      ={252,125,765,68,150,375,117,1,190,43},
        [PN_CHAPTER_RIDGE]    ={233,26,605,73,154,385,25,12,151,42},
        [PN_CHAPTER_TIDE]     ={240,250,950,68,149,372,35,54,152,44},
        [PN_CHAPTER_ENGRAVED_WAVE]     ={277,119,762,73,154,377,112,3,190,43},
        [PN_CHAPTER_FISHTAIL] ={244,89,935,103,186,360,402,40,220,41},
        [PN_CHAPTER_RAIN]     ={223,43,594,78,164,386,40,15,151,42},
        [PN_CHAPTER_OFFSET_DISC]   ={254,120,930,86,167,365,0,7,181,43},
        [PN_CHAPTER_FAULT]    ={214,288,956,79,166,387,12,13,233,172},
        [PN_CHAPTER_SPINE]    ={232,200,916,74,158,364,49,61,92,70},
        [PN_CHAPTER_AXIAL]    ={239,65,959,108,187,351,454,17,116,58},
        [PN_CHAPTER_TYPEBLOCK]={232,390,966,70,152,382,16,17,305,181},
        [PN_CHAPTER_OPEN_FRAME]    ={240,126,845,75,153,360,0,0,0,0},
        [PN_CHAPTER_RISING_SLASH]  ={232,425,971,79,156,362,34,8,267,149},
        [PN_CHAPTER_RAISED_LABEL]  ={236,287,738,94,168,347,358,0,277,96},
        [PN_CHAPTER_ARROW_BAND]    ={231,85,706,101,178,336,43,3,137,66},
        [PN_CHAPTER_CROSS_RULE]    ={184,286,919,39,115,360,41,15,185,95},
        [PN_CHAPTER_SPLIT_REGISTER]={176,301,874,45,125,364,30,11,205,132},
        [PN_CHAPTER_ROUND_BADGE]   ={197,234,912,42,124,370,0,0,0,0},
        [PN_CHAPTER_DIAMOND_TAB]   ={182,215,730,44,121,360,0,0,166,110},
    };
    return design<PN_CHAPTER_STYLE_COUNT && plates[design].height?&plates[design]:0;
}
static inline int pn_press_scale(int coordinate,int width){return (coordinate*width+512)/1024;}
/// 艺术章首按实际字面留出纸白。/ Reserve an ink-free title bay in each art opener.
static inline bool pn_chapter_art_plate(unsigned design){
    return design==PN_CHAPTER_DRYBRUSH || design==PN_CHAPTER_ENGRAVED_WAVE || design==PN_CHAPTER_OFFSET_DISC;
}
/// 参考版式的题名须容于上下饰线之间，放大字体时改排在章号下。/ A reference title must clear the upper and lower rules; oversized type uses the compact masthead.
static inline bool pn_chapter_inline(unsigned design,int width,int ascent){
    if(width<420)return false;
    const pn_press_geometry_t *p=pn_press_geometry(design);
    return (design<PN_CHAPTER_OPEN_FRAME && design!=PN_CHAPTER_TICKET && !pn_chapter_art_plate(design)) || !p || ascent<=pn_press_scale(p->title_width/3+6,width);
}
/// 反白跨栏的共同墨色边界，半字节帧按像素裁切。/ Shared knockout boundary in the packed frame.
static inline int pn_chapter_reverse_width(unsigned design,int width){return design==PN_CHAPTER_ARROW_BAND?width:design==PN_CHAPTER_RIBBON?pn_press_scale(403,width):0;}
/// 长题名改用紧凑的章号行，下一行留给完整题名。/ Give long titles the full measure under a compact number line.
static inline int pn_press_header_height(int width){return pn_press_scale(86,width)+4;}
/// 中轴版默认居中，显式对齐优先。/ The axial design centers by default and honors explicit overrides.
static inline uint8_t pn_chapter_alignment(unsigned design,uint8_t align){return !align && (design==PN_CHAPTER_AXIAL || design==PN_CHAPTER_FISHTAIL || design==PN_CHAPTER_RAISED_LABEL)?2:align;}
/// 首行题名的光学位置和字身外留白。/ Optical position and leading of the opening title line.
static inline pn_chapter_insets_t pn_press_opening(const pn_press_geometry_t *plate,int width,int ascent,int line_height,bool beside){
    int height=pn_press_scale(plate->height,width);
    if(!beside)return (pn_chapter_insets_t){0,0,pn_press_header_height(width),0,false};
    int center=pn_press_scale((plate->title_top+plate->title_bottom)/2,width);
    int top=center-ascent*7/10;if(top<0)top=0;
    int bottom=height-top-line_height;if(bottom<0)bottom=0;
    // 扣除汉字左边承和基线以上留白，按字面而非字身对齐。/ Align the ink rather than the em square, allowing for the CJK sidebearing.
    int left=pn_press_scale(plate->left,width)-pn_press_scale(plate->title_bottom-plate->title_top,width)/10;
    return (pn_chapter_insets_t){left,width-pn_press_scale(plate->right,width),top,bottom,false};
}
/// 留白随栏宽缩放；顶部空间仅由章首占用。/ Scale gutters to the column; reserve top space only on the opening row.
static inline pn_chapter_insets_t pn_chapter_insets(unsigned design,int width){
    (void)width;
    if(design==PN_CHAPTER_RAIL)return (pn_chapter_insets_t){PN_CHAPTER_RAIL_PAD,0,0,0,true};
    return (pn_chapter_insets_t){0};
}

/// 同源分页的当前行可用宽度。/ Resolve the shared gutters of the current heading row.
static inline pn_chapter_insets_t pn_chapter_row_insets(unsigned design,int width,bool first){
    const pn_press_geometry_t *plate=pn_press_geometry(design);
    if(first && plate)return pn_press_opening(plate,width,0,0,width>=420);
    return pn_chapter_insets(design,width);
}
