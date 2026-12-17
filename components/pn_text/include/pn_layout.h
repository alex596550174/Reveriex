/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：有界文本分页节点；字体度量由调用方提供。
 * English: bounded text page nodes using caller-provided font metrics.
 * 冻结：不栅格化、不分配、不保存永久页码；失败不消费reader。
 * Frozen: no rasterization, allocation or permanent page numbers; failures do not consume the reader.
 */
#pragma once
#include "pn_chapter_style.h"
#include "pn_text.h"
#define PN_PAGE_GLYPHS_MAX 4096

/// 英文词内的字母、数字和连接符。/ Letters, digits and connectors kept together within Latin words.
static inline bool pn_layout_word_char(uint32_t c){
    return (c>='A' && c<='Z') || (c>='a' && c<='z') || (c>='0' && c<='9') ||
           c=='_' || c=='-' || c==0x27 || c==0x2019;
}
/// 英文词间分隔符放不下时挂在行尾，保留源位置，下一行从单词开始。/ Keep an overflowing word separator at the margin so the next line starts with the word.
static inline bool pn_layout_hang_space(uint32_t left,uint32_t right){
    return pn_layout_word_char(left) && (right==' ' || right=='\t');
}
/// 取得行内断行字符（非文本节点返回零）。/ Read a line-break code point, or zero for non-text nodes.
typedef uint32_t (*pn_layout_codepoint_fn)(const void *nodes,size_t index);
/// 在放得下的前缀中取最靠右的可断点；整行无断点时按行宽推进。/ Find the rightmost legal boundary, hard-wrapping only if the entire prefix is unbreakable.
size_t pn_layout_wrap_cut(const void *nodes,size_t begin,size_t limit,uint32_t following,pn_layout_codepoint_fn codepoint);

/// 标点字形沿行进方向的墨迹范围（26.6）；空范围表示没有可靠度量。/ Punctuation ink along the inline axis (26.6); an empty range means metrics are unavailable.
typedef struct {int16_t start,end,em;} pn_punct_box_t;
typedef struct {uint32_t cp;int32_t advance;pn_punct_box_t ink;} pn_layout_punct_t;
/// 是否需要为此标点测量轮廓。/ Whether this punctuation requires outline metrics.
bool pn_layout_punct_measured(uint32_t cp);
/// 按 W3C 相邻标点与行首规则求字形原点。/ Position a glyph according to W3C adjacent-punctuation and line-start rules.
int32_t pn_layout_punct_origin(int32_t x,pn_layout_punct_t before,pn_layout_punct_t glyph,bool line_start);
/// 行尾先压缩空白，再视需要将一个点号悬挂在有实际余量的边距内。/ Trim trailing space before letting one otherwise overflowing stop or comma hang into the available margin.
bool pn_layout_punct_fits(pn_layout_punct_t glyph,int32_t x,int32_t right,int32_t margin);
/// 首尾对齐时保留标点的紧邻关系及西文词内间距。/ Keep adjacent punctuation and Latin word interiors intact when justifying.
bool pn_layout_justify_gap(uint32_t left,uint32_t right,bool has_wide);
/// 行末已压缩的宽度；悬挂部分不计入对齐。/ Trimmed line-end edge, excluding any hanging part from alignment.
int32_t pn_layout_punct_edge(pn_layout_punct_t glyph,int32_t x,int32_t right);

typedef struct {
    void *ctx; ///< 字体上下文 / Font context
    pn_status_t (*advance)(void *,uint32_t,int32_t *); ///< 26.6像素度量，含空白 / 26.6 pixel advance including whitespace
    pn_status_t (*heading_advance)(void *,uint32_t,int32_t *); ///< 可选：TXT章节标题26.6像素度量，NULL同正文 / Optional TXT chapter heading 26.6 advance; NULL uses body advance
    int heading_line_height; ///< 可选：TXT章节标题行高，0同正文 / Optional TXT chapter heading line height, 0 uses body
    int heading_ascent; ///< 可选：TXT章节标题上伸，0同正文 / Optional TXT chapter heading ascent, 0 uses body
    pn_status_t (*quote_advance)(void *,uint32_t,int32_t *); ///< 可选：引号文字的字宽 / Optional quote-glyph advance
    int quote_line_height,quote_ascent; ///< 引号段需要的垂直度量 / Vertical metrics required by quote paragraphs
    pn_status_t (*ink_bounds)(void *,uint32_t,bool,int *,int *); ///< 正文与引号字形基线上下的墨迹范围 / Ink above and below the baseline for body or quoted glyphs
    pn_status_t (*punct_ink)(void *,uint32_t,bool,pn_punct_box_t *); ///< 正文字体的标点墨迹度量 / Body punctuation ink metrics
} pn_font_metrics_t;
typedef struct {
    int width; ///< 正文区域宽度，不含边距 / Content width excluding margins
    int height; ///< 正文区域高度 / Content height
    int line_height; ///< 基线间距 / Baseline spacing
    int ascent; ///< 首行基线距离顶部 / First baseline distance from top
    int indent; ///< 段首缩进像素 / Paragraph indentation pixels
    int paragraph_gap; ///< 换段额外间距 / Extra paragraph gap
    int32_t letter_spacing_64; ///< 字间额外26.6间距，-2048..4096 / Extra inter-glyph spacing in 26.6 units, -2048 through 4096
    bool compact_paragraphs; ///< TXT忽略重复空行的额外高度，源字符仍保留 / TXT collapses repeated blank-line height while retaining source characters
    uint8_t chapter_align; ///< 章节标题对齐：0默认、1左、2中、3右 / Chapter heading alignment: 0 default, 1 left, 2 center, 3 right
    uint8_t chapter_gap; ///< 章节标题段后间距：0默认、1紧凑、2宽松、3宽敞 / Chapter heading trailing gap: 0 default, 1 compact, 2 loose, 3 wide
    bool chapter_style_txt; ///< 是否启用TXT独立章节行识别与标题排版 / Enable TXT standalone chapter-line detection and heading layout
    uint8_t chapter_style; ///< 章节装饰及留白 / Chapter design and insets
    bool baseline_grid; ///< 横排正文共享从页顶起算的基线 / Horizontal body rows share a page-anchored baseline grid
    bool punctuation_spacing; ///< 中文标点压缩及条件悬挂 / CJK punctuation trimming and conditional hanging
    bool balance_body; ///< 按实际墨迹平衡横排正文区域两端 / Balance the horizontal body viewport by its ink bounds
    int balance_bias; ///< 版心外上下可见留白之差 / Difference between visible gaps outside the block edges
    int hanging_margin; ///< 允许使用的行尾边距像素 / Available inline-end margin in pixels
    bool simple_epub; ///< Use reader typography for EPUB text and paragraph spacing
    bool components; ///< EPUB 组件横排 / Horizontal EPUB components
    bool comic; ///< 仅图片 / Images only
} pn_layout_t;
/// 125% 起沿用字号比例。更紧的档位在紧凑档与带标点余量的最密网格间插值。/ Follow size ratios from 125%; interpolate tighter settings down to the densest grid with room for punctuation.
static inline int pn_layout_body_pitch(int pixels,int percent){
    if(percent>=125)return pixels*percent/100;
    int minimum=(pixels*9+7)/8,compact=pixels*125/100;
    return minimum+((compact-minimum)*(percent-100)+12)/25;
}
/// 基线留出约八分之一字高给下伸。/ Reserve about one eighth of an em below the baseline.
static inline int pn_layout_body_ascent(int pixels,int pitch){return (pixels*7+4)/8+(pitch-pixels)/2;}
/// 墨迹在正文区域上下的留白相等，半像素差向页首取整。/ Equalize the ink gaps at both block edges, rounding half pixels towards the block start.
static inline int pn_layout_balance_offset(int height,int first,int last,int bias){
    int spare=height-(last-first);
    if(spare<0)return 0;
    int start=(spare+bias)/2;
    if(start<0)start=0;
    if(start>spare)start=spare;
    return start-first;
}
// Complete the baseline grid virtually so a short page keeps the full-page origin.
static inline int pn_body_balance(const pn_layout_t *layout,int top,int bottom,int last_baseline){
    int pitch=layout->line_height;
    // Center the same complete rows on every page, independent of edge glyphs.
    if(layout->baseline_grid){
        int spare=layout->height%pitch;
        int shift=(spare+layout->balance_bias)/2;
        if(shift<0)shift=0;
        if(shift>spare)shift=spare;
        if(bottom+shift>layout->height)shift=layout->height-bottom;
        return shift>0?shift:0;
    }
    int available=layout->height-(last_baseline-layout->ascent)-pitch;
    if(available>=pitch)bottom+=available/pitch*pitch;
    return pn_layout_balance_offset(layout->height,top,bottom,layout->balance_bias);
}
/// 为合成加粗预留轮廓扩张的像素。/ Reserve the pixels added by synthetic weight.
static inline int pn_layout_ink_pad(int pixels,int weight){return weight>0?(pixels*weight+191)/192:0;}
/// 特殊行之后回到网格，零散段距积满一行后留白。/ Return to the grid after an exceptional row and accumulate fractional paragraph gaps into full rows.
static inline int pn_layout_grid_advance(const pn_layout_t *layout,int end,int gap,int *carry){
    if(!layout->baseline_grid)return end+gap;
    int pitch=layout->line_height;
    int extra=*carry+gap;
    *carry=extra%pitch;
    return ((end+pitch-1)/pitch + extra/pitch)*pitch;
}
typedef struct {
    pn_text_char_t source; ///< 字符与原文件范围 / Character and original range
    int32_t x_64; ///< 行内26.6位置 / Horizontal 26.6 position
    int baseline; ///< 区域内基线 / Baseline within content area
    int32_t advance_64; ///< 字形度量 / Glyph advance
    uint8_t heading; ///< 正文为零；长题名可移到章号行下 / Zero for body; long titles can move below the number line
    uint8_t quote; ///< 位于已配对双引号内部 / Inside a matched double-quote span
    uint16_t chapter_mark; ///< 保留源锚点的章号标记 / Ordinal presentation attached to the source anchor
    pn_punct_box_t punct_ink; ///< 标点墨迹，尺寸不变，仅调整空白 / Punctuation ink, used to adjust spacing without scaling
} pn_page_glyph_t;

enum { PN_TXT_WIDE_HEADING=2 }; ///< 整栏题名行 / Full-column title row

/// 判断一行独立文本（不含换行）是否为常见中英文章节标题。/ Check whether a standalone line of codepoints (without newline) matches a common CJK/English chapter heading.
bool pn_text_is_chapter_line(const uint32_t *cps,size_t count);
/// 识别有题名的中英文章号，返回题名起点。/ Parse a numbered heading with a subtitle and return the subtitle offset.
size_t pn_chapter_prefix(const uint32_t *chars,size_t count,uint16_t *mark);
enum { PN_CHAPTER_PREFIX_LIMIT=48, PN_CHAPTER_LABEL_BYTES=3*PN_CHAPTER_PREFIX_LIMIT+1 };
/// 将已识别的源章号转为 UTF-8，仅去除两端分隔符。/ Encode a recognized source ordinal in UTF-8, trimming surrounding separators only.
void pn_chapter_label(const uint32_t *chars,size_t count,char out[PN_CHAPTER_LABEL_BYTES]);
/// 汉字间额外分摊不超过四分之一字宽；英文词间距沿用原阈值。/ Limit extra CJK spacing to a quarter of a glyph; keep the existing limit for Latin word spacing.
static inline bool pn_layout_justify_fits(int32_t slack,size_t gaps,int32_t wide_advance){
    return gaps && (!wide_advance || (int64_t)slack*4<=(int64_t)wide_advance*(int64_t)gaps);
}
/// 安全叠加字间距（负字间距保留正向步进下限，防止窄字重叠或死循环）。/ Safely apply letter spacing (negative tracking preserves a positive advance floor against overlap or loops).
static inline int32_t pn_layout_tracked_advance(int32_t advance_64,int32_t letter_spacing_64){
    if(advance_64<=0)return advance_64;
    if(letter_spacing_64>=0)return advance_64+letter_spacing_64;
    int32_t floor_step=advance_64/2;
    if(floor_step<64)floor_step=advance_64<64?advance_64:64;
    int32_t step=advance_64+letter_spacing_64;
    return step<floor_step?floor_step:step;
}
typedef struct {
    pn_page_glyph_t *glyphs; ///< 调用方缓冲，最多4096项 / Caller buffer, up to 4096 entries
    size_t capacity; ///< 缓冲容量 / Buffer capacity
    size_t count; ///< 有效字符数量，含换行 / Valid character count including newlines
    uint64_t begin; ///< 页首源位置 / Page start source position
    uint64_t end; ///< 下页源位置 / Next page source position
    bool next_paragraph_start; ///< 下页是否从段首开始 / Whether next page starts a paragraph
    bool valid; ///< 仅成功返回后可用 / Usable only after successful return
} pn_text_page_t;
/// 返回共享页节点并推进reader；EMPTY为EOF；错误清valid/count，glyph缓冲可有部分内容。
/// Return shared page nodes and advance reader; EMPTY means EOF; errors clear valid/count but may leave partial buffer contents.
pn_status_t pn_text_paginate(pn_text_reader_t *reader,const pn_layout_t *layout,
    const pn_font_metrics_t *metrics,bool paragraph_start,pn_text_page_t *page);
/// 在已知字符边界截断本页，标题和引号仍依据完整源段落。/ End the page at a known character boundary while measuring headings and quotes against the full source paragraph.
pn_status_t pn_text_paginate_ending_at(pn_text_reader_t *reader,const pn_layout_t *layout,
    const pn_font_metrics_t *metrics,bool paragraph_start,uint64_t end,pn_text_page_t *page);
