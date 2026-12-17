/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：有界文本分页节点；字体度量由调用方提供。
 * English: bounded text page nodes using caller-provided font metrics.
 * 冻结：不栅格化、不分配、不保存永久页码；失败不消费reader。
 * Frozen: no rasterization, allocation or permanent page numbers; failures do not consume the reader.
 */
#include "pn_layout.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {const uint8_t *data;size_t size;} memory_t;
static pn_status_t read_at(void *ctx,uint64_t offset,uint8_t *out,size_t cap,size_t *n){memory_t *m=ctx;size_t take=m->size-(size_t)offset;if(take>cap)take=cap;memcpy(out,m->data+offset,take);*n=take;return PN_OK;}
static pn_status_t advance(void *ctx,uint32_t cp,int32_t *out){(void)ctx;*out=cp<128?5*64:10*64;return PN_OK;}
static pn_status_t ink(void *ctx,uint32_t cp,bool quote,int *above,int *below){
    (void)ctx;(void)quote;
    *above=cp=='W'?11:6;*below=cp=='W'?3:2;
    return PN_OK;
}
static pn_status_t punctuation_ink(void *ctx,uint32_t cp,bool quote,pn_punct_box_t *out){
    (void)ctx;(void)quote;
    *out=cp==0xff08?(pn_punct_box_t){6*64,9*64,10*64}:(pn_punct_box_t){64,3*64,10*64};
    return PN_OK;
}
static void test_body_punctuation(void){
    const char *source="山山，海";
    memory_t sample={(const uint8_t *)source,strlen(source)};
    pn_text_source_t src={&sample,sample.size,read_at,NULL};
    pn_layout_t layout={.width=20,.height=60,.line_height=20,.ascent=9,
        .baseline_grid=true,.punctuation_spacing=true,.balance_body=true,.hanging_margin=8};
    pn_font_metrics_t metrics={.advance=advance,.ink_bounds=ink,.punct_ink=punctuation_ink};
    pn_page_glyph_t glyphs[12];
    pn_text_page_t page={.glyphs=glyphs,.capacity=12};
    pn_text_reader_t reader;
    assert(pn_text_open(&reader,&src,PN_TEXT_UTF8)==PN_OK);
    assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==4);
    assert(glyphs[2].x_64==20*64 && glyphs[2].baseline==glyphs[1].baseline);
    assert(glyphs[3].baseline-glyphs[0].baseline==20);
    assert(glyphs[0].baseline==layout.ascent); // one unused row
    layout.hanging_margin=0;
    assert(pn_text_seek(&reader,0)==PN_OK && pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK);
    assert(glyphs[1].baseline==glyphs[2].baseline && glyphs[0].baseline<glyphs[1].baseline && glyphs[2].x_64==10*64);
    source="（山。」（海";
    sample=(memory_t){(const uint8_t *)source,strlen(source)};src.size=sample.size;layout.width=70;
    assert(pn_text_open(&reader,&src,PN_TEXT_UTF8)==PN_OK && pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK);
    assert(page.count==6 && glyphs[0].x_64==-5*64 && glyphs[1].x_64==5*64);
    assert(glyphs[2].x_64==15*64 && glyphs[3].x_64==20*64 && glyphs[4].x_64==25*64);
}
int main(void){
    test_body_punctuation();
    assert(pn_layout_body_pitch(44,160)==70);
    assert(pn_layout_body_pitch(44,185)==81);
    // 字面仅去除题名分隔，保留数字写法、单位和英文词间空格。/ Trim title delimiters but preserve numeral spelling, units and English spacing.
    char source_label[PN_CHAPTER_LABEL_BYTES];
    const uint32_t chinese_label[]={0x3000,0x7b2c,'0','5','5',0x56de,0xff1a,' '};
    pn_chapter_label(chinese_label,sizeof chinese_label/sizeof *chinese_label,source_label);
    assert(!strcmp(source_label,"第055回"));
    const uint32_t english_label[]={'C','h','a','p','t','e','r',' ','0','7',' ','-', ' '};
    pn_chapter_label(english_label,sizeof english_label/sizeof *english_label,source_label);
    assert(!strcmp(source_label,"Chapter 07"));
    const uint8_t bytes[]="one two three four five\nabcdef\nXYZ";
    memory_t m={bytes,sizeof bytes-1};pn_text_source_t source={&m,m.size,read_at,NULL};pn_text_reader_t reader;
    assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
    pn_layout_t layout={.width=25,.height=24,.line_height=10,.ascent=8,.indent=0,.paragraph_gap=0};
    pn_font_metrics_t metrics={.ctx=NULL,.advance=advance};pn_page_glyph_t glyphs[100];pn_text_page_t page={.glyphs=glyphs,.capacity=100};
    uint32_t gathered[100];size_t total=0;bool paragraph=true;unsigned pages=0;
    for(;;){uint64_t begin=reader.cursor;pn_status_t status=pn_text_paginate(&reader,&layout,&metrics,paragraph,&page);if(status==PN_EMPTY)break;assert(status==PN_OK && page.valid && page.begin==begin && page.end>begin && page.end==reader.cursor);pages++;
        for(size_t i=0;i<page.count;i++){assert(total<100);gathered[total++]=page.glyphs[i].source.codepoint;assert(page.glyphs[i].x_64>=0 && page.glyphs[i].baseline<=24);}
        paragraph=page.next_paragraph_start;
    }
    assert(pages>=3 && total==m.size);for(size_t i=0;i<total;i++)assert(gathered[i]==bytes[i]);
    assert(pn_text_seek(&reader,0)==PN_OK);page.capacity=1;
    assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_LIMIT && !page.valid && page.count==0 && reader.cursor==0);
    layout.width=4;page.capacity=100;
    assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_LIMIT && reader.cursor==0);
    const uint8_t cjk[]={0xe4,0xb8,0xad,0xe4,0xb8,0xad,0xef,0xbc,0x8c,0xe4,0xb8,0xad};
    m=(memory_t){cjk,sizeof cjk};source.size=m.size;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
    layout=(pn_layout_t){.width=20,.height=30,.line_height=10,.ascent=8};
    assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==4);
    assert(page.glyphs[0].baseline==8 && page.glyphs[1].baseline==18 && page.glyphs[2].baseline==18);
    assert(page.glyphs[2].source.codepoint==0xff0c && page.glyphs[2].x_64==640);
    // 满页保留设定行距，缩进再大也为首字让位。/ Keep the requested pitch on full pages and reserve room for the first glyph.
    const uint8_t rows[]="山山山山山山山山山山山山";
    m=(memory_t){rows,sizeof rows-1};source.size=m.size;
    layout=(pn_layout_t){.width=20,.height=45,.ascent=8,.compact_paragraphs=true};
    for(int pitch=10;pitch<=11;pitch++){
        layout.line_height=pitch;
        assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
        assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==8);
        for(size_t i=0;i<page.count;i++)assert(glyphs[i].baseline==8+(int)(i/2)*pitch);
    }
    layout.indent=16;
    assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
    assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && glyphs[0].x_64==10*64);
    const uint8_t brackets[]="山山山［海］";
    m=(memory_t){brackets,sizeof brackets-1};source.size=m.size;
    layout=(pn_layout_t){.width=40,.height=30,.ascent=8,.line_height=10};
    assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
    assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==6);
    assert(glyphs[2].baseline==8 && glyphs[3].baseline==18 && glyphs[5].baseline==18);
    // 段距和高字形过后回到网格，普通正文在下一页使用相同的行位。/ Rejoin the grid after paragraph gaps and tall glyphs, keeping ordinary rows aligned across turns.
    const uint8_t gridded[]="山山\n山山\nW\n山山\n山山\n山山\n山山\n山山\n山山\n";
    m=(memory_t){gridded,sizeof gridded-1};source.size=m.size;
    layout=(pn_layout_t){.width=40,.height=50,.line_height=10,.ascent=8,.paragraph_gap=4,.compact_paragraphs=true,.baseline_grid=true};
    metrics.ink_bounds=ink;
    assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
    bool grid_paragraph=true;unsigned grid_pages=0;uint64_t grid_end=0;
    while(grid_end<source.size){
        assert(pn_text_paginate(&reader,&layout,&metrics,grid_paragraph,&page)==PN_OK);
        assert(page.begin==grid_end && page.end>grid_end);
        for(size_t j=0;j<page.count;j++)if(glyphs[j].source.codepoint==0x5c71)assert(glyphs[j].baseline%10==8);
        if(!grid_pages)assert(glyphs[0].baseline==8 && glyphs[3].baseline==18 && glyphs[6].baseline==31);
        grid_pages++;grid_end=page.end;grid_paragraph=page.next_paragraph_start;
    }
    assert(grid_pages>=2 && pn_layout_body_pitch(42,100)==48 && pn_layout_body_pitch(42,125)==52);
    // 字间距只改变字符之间的位置，不改变源位置。/ Tracking changes inter-glyph positions without changing source locations.
    const uint8_t tracked[]="ABCD";m=(memory_t){tracked,4};source.size=4;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
    layout=(pn_layout_t){.width=20,.height=20,.line_height=10,.ascent=8,.letter_spacing_64=2*64};
    assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==4);
    assert(glyphs[1].x_64==7*64 && glyphs[2].x_64==14*64 && glyphs[3].x_64==0 && glyphs[3].baseline==18);
    for(unsigned round=0;round<200;round++) {
        uint8_t input[600];uint32_t state=round+1;
        for(size_t i=0;i<sizeof input;i++){state=state*1664525u+1013904223u;input[i]=(state%9==0)?10:(state%5==0)?32:(uint8_t)('a'+state%26);}
        m=(memory_t){input,sizeof input};source.size=m.size;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
        layout=(pn_layout_t){.width=20+(int)(round%10)*5,.height=20+(int)(round%4)*10,.line_height=10,.ascent=8,.indent=round%3};
        bool para=true;size_t seen=0;
        for(;;){pn_status_t status=pn_text_paginate(&reader,&layout,&metrics,para,&page);if(status==PN_EMPTY)break;assert(status==PN_OK && page.count && page.valid);for(size_t i=0;i<page.count;i++){assert(seen<sizeof input);assert(page.glyphs[i].source.codepoint==input[seen]);assert(page.glyphs[i].source.begin==seen && page.glyphs[i].source.end==seen+1);seen++;}para=page.next_paragraph_start;}
        assert(seen==sizeof input);
    }
    const uint8_t compact[]="AB\n\n\nC";m=(memory_t){compact,sizeof compact-1};source.size=m.size;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
    layout=(pn_layout_t){.width=100,.height=100,.line_height=10,.ascent=8,.paragraph_gap=3,.compact_paragraphs=true};page.capacity=100;
    assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==sizeof compact-1 && page.end==sizeof compact-1 && glyphs[5].baseline==21);
    uint8_t blank[5000];memset(blank,10,sizeof blank);m=(memory_t){blank,sizeof blank};source.size=m.size;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);size_t consumed=0;
    for(;;){pn_status_t s=pn_text_paginate(&reader,&layout,&metrics,true,&page);if(s==PN_EMPTY)break;assert(s==PN_OK && page.count && page.end>page.begin);consumed+=page.count;}assert(consumed==sizeof blank);
    // 两端对齐：自动折行的中文/混排/多词英文行贴齐右边距，段末与硬换行不拉伸，英文单词不被拆散。
    // Full justification: wrapped CJK/mixed/multi-word Latin lines flush right, paragraph/hard-break lines stay left-aligned, Latin words stay intact.
    {const uint8_t j_cjk[]="\xe4\xb8\xad\xe6\x96\x87\xe6\x8e\x92\xe7\x89\x88"; // 4 CJK chars = 40px, width 34px -> 3 on line 1 (30px -> +4px), 1 on line 2
     m=(memory_t){j_cjk,sizeof j_cjk-1};source.size=m.size;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
     layout=(pn_layout_t){.width=34,.height=30,.line_height=10,.ascent=8};
     assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==4);
     assert(glyphs[0].x_64==0 && glyphs[2].x_64+10*64==34*64 && glyphs[3].x_64==0 && glyphs[3].baseline==18);
     const uint8_t j_mix[]="\xe4\xb8\xad" "ab" "\xe6\x96\x87\xe6\x8e\x92"; // 中(10) a(5) b(5) 文(10) = 30px; width 33px -> 中 a b 文 on line 1, 排 on line 2; "ab" stays contiguous (b.x - a.x == 5*64)
     m=(memory_t){j_mix,sizeof j_mix-1};source.size=m.size;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
     layout=(pn_layout_t){.width=33,.height=30,.line_height=10,.ascent=8};
     assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==5);
     assert(glyphs[2].x_64-glyphs[1].x_64==5*64 && glyphs[3].x_64+10*64==33*64 && glyphs[4].x_64==0);
     const uint8_t j_en[]="aa bb cc dd"; // width 35 -> "aa bb " or "aa bb" wraps before cc/dd; "aa bb" (25px) justifies space to flush 35px
     m=(memory_t){j_en,sizeof j_en-1};source.size=m.size;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
     layout=(pn_layout_t){.width=35,.height=30,.line_height=10,.ascent=8};
     assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==sizeof j_en-1);
     assert(glyphs[1].x_64-glyphs[0].x_64==5*64 && glyphs[4].x_64+5*64==35*64);}
    // 负字间距防重叠夹紧 + TXT 章节行识别与居中排版。/ Negative tracking floor clamping + TXT chapter heading detection and centered layout.
    {const uint8_t tight[]="ABCDEF";m=(memory_t){tight,6};source.size=m.size;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
     layout=(pn_layout_t){.width=100,.height=30,.line_height=10,.ascent=8,.letter_spacing_64=-4*64};
     assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==6);
     // advance=5px, -4px clamped to >=2.5px (160/64), ensuring strictly increasing x_64
     assert(glyphs[1].x_64>glyphs[0].x_64 && glyphs[1].x_64==160);
     const uint32_t zh_ch[]={0x7b2c,0x4e00,0x7ae0,0x20,0x5f00,0x7bc7}; // 第一章 开篇
     const uint32_t zh_prose[]={0x7b2c,0x4e00,0x7ae0,0x5f88,0x597d,0x770b,0x3002}; // 第一章很好看。
     const uint32_t zh_quote_title[]={0x7b2c,0x4e8c,0x7ae0,0x20,0x201c,0x591c,0x96e8,0x201d}; // 第二章 “夜雨”
     const uint32_t zh_quote_prose[]={0x201c,0x7b2c,0x4e00,0x7ae0,0x5f88,0x597d,0x770b,0x201d}; // “第一章很好看”
     const uint32_t zh_body_prefix[]={0x6b63,0x6587,0x20,0x7b2c,0x4e00,0x7ae0,0x20,0x521d,0x9047}; // 正文 第一章 初遇
     const uint32_t zh_extra[]={0x756a,0x5916,0x4e00,0x20,0x5f52,0x9014}; // 番外一 归途
     const uint32_t zh_vol[]={0x5377,0x4e0a}; // 卷上
     const uint32_t en_part[]={'P','a','r','t',' ','1',':',' ','D','a','w','n'};
     const uint32_t en_prose[]={'P','a','r','t',' ','o','f',' ','i','t'};
     assert(pn_text_is_chapter_line(zh_ch,6) && !pn_text_is_chapter_line(zh_prose,7));
     assert(!pn_text_is_chapter_line(zh_prose,6));
     assert(pn_text_is_chapter_line(zh_quote_title,8) && !pn_text_is_chapter_line(zh_quote_prose,8));
     assert(pn_text_is_chapter_line(zh_body_prefix,9) && pn_text_is_chapter_line(zh_extra,6) && pn_text_is_chapter_line(zh_vol,2));
     assert(pn_text_is_chapter_line(en_part,12) && !pn_text_is_chapter_line(en_prose,10));
     const uint8_t txt_ch[]="\xe7\xac\xac\xe4\xb8\x80\xe7\xab\xa0\n" "AB";
     m=(memory_t){txt_ch,sizeof txt_ch-1};source.size=m.size;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
     layout=(pn_layout_t){.width=100,.height=60,.line_height=10,.ascent=8,.indent=10,.paragraph_gap=4,.chapter_align=2,.chapter_gap=2,.chapter_style_txt=true};
     assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==6);
     assert(glyphs[0].heading==1 && glyphs[0].x_64==(100-30)*64/2 && glyphs[4].heading==0 && glyphs[4].x_64==10*64 && glyphs[4].baseline==8+10+6);}
    // 引号内换页后继续标记，成对边界及未配对引号保持原样。/ A quotation remains styled across page turns; delimiters and unmatched quotes stay plain.
    {
        const uint8_t body[]="　　“甲乙丙丁戊己庚辛”\n甲乙丙丁戊己庚辛";
        m=(memory_t){body,sizeof body-1};source.size=m.size;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
        layout=(pn_layout_t){.width=50,.height=35,.line_height=10,.ascent=8,.indent=10,.paragraph_gap=3,.compact_paragraphs=true};
        metrics.quote_advance=advance;
        assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.end<m.size);
        assert(glyphs[2].source.codepoint==0x201c && glyphs[2].x_64==10*64);
        assert(glyphs[page.count-1].baseline==28);
    }
    const uint8_t quotes[]="甲“乙丙丁戊己庚”辛\n壬“未配对\n";
    m=(memory_t){quotes,sizeof quotes-1};source.size=m.size;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
    layout=(pn_layout_t){.width=35,.height=24,.line_height=10,.ascent=8};
    metrics.quote_advance=advance;metrics.quote_line_height=12;metrics.quote_ascent=9;
    bool para=true;uint64_t offset=0;size_t quoted=0;unsigned quote_pages=0;
    while(pn_text_paginate(&reader,&layout,&metrics,para,&page)==PN_OK){
        bool has_quote=false;
        for(size_t i=0;i<page.count;i++){
            assert(glyphs[i].source.begin==offset && glyphs[i].quote==(offset>=6 && offset<24));
            offset=glyphs[i].source.end;
            if(glyphs[i].quote){assert(glyphs[i].baseline%12==9);quoted++;has_quote=true;}
        }
        if(has_quote)quote_pages++;
        para=page.next_paragraph_start;
    }
    assert(offset==m.size && quoted==6 && quote_pages>=2);
    assert(pn_text_seek(&reader,0)==PN_OK && pn_text_paginate_ending_at(&reader,&layout,&metrics,true,9,&page)==PN_OK);
    assert(page.end==9 && page.count==3 && glyphs[2].quote && reader.source.size==m.size);
    // 引号只影响所在行；页尾放不下时整行回退，保留源字节。/ Only the quote row grows; defer it intact when it cannot fit, retaining source bytes.
    const uint8_t late_quote[]="甲甲甲甲甲甲“乙”甲甲甲";
    m=(memory_t){late_quote,sizeof late_quote-1};source.size=m.size;
    layout=(pn_layout_t){.width=30,.height=31,.line_height=10,.ascent=8};
    assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
    assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.end==18 && page.count==6);
    assert(glyphs[0].baseline==8 && glyphs[3].baseline==18);
    assert(pn_text_paginate(&reader,&layout,&metrics,page.next_paragraph_start,&page)==PN_OK);
    assert(page.begin==18 && page.end==m.size && glyphs[1].quote && glyphs[1].baseline==9);
    const uint8_t rail[]="第二章 书页\n正文";
    m=(memory_t){rail,sizeof rail-1};source.size=m.size;assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
    layout=(pn_layout_t){.width=100,.height=60,.line_height=10,.ascent=8,.chapter_style_txt=true,.chapter_style=true};
    assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==9);
    assert(glyphs[0].heading && glyphs[0].x_64==PN_CHAPTER_RAIL_PAD*64 && glyphs[0].baseline<glyphs[4].baseline);
    assert(glyphs[4].heading && glyphs[4].source.begin==10 && !glyphs[7].heading);
    for(unsigned design=PN_CHAPTER_DIAGONAL;design<PN_CHAPTER_STYLE_COUNT;design++){
        if(!pn_chapter_style_available(design))continue;
        assert(pn_text_seek(&reader,0)==PN_OK);
        layout.width=64;layout.chapter_style=(uint8_t)design;layout.chapter_align=3;
        assert(pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK && page.count==9);
        pn_chapter_insets_t inset=pn_chapter_insets(design,layout.width);
        for(size_t i=0;i<page.count;i++){
            if(!glyphs[i].heading || glyphs[i].source.codepoint==10 || glyphs[i].source.codepoint==' ')continue;
            assert(glyphs[i].x_64>=inset.left*64 && glyphs[i].x_64+glyphs[i].advance_64<=(layout.width-inset.right)*64);
        }
        assert(glyphs[0].chapter_mark==4 && glyphs[1].chapter_mark==PN_CHAPTER_PREFIX);
        assert(glyphs[0].advance_64==0 && glyphs[3].advance_64==0 && glyphs[4].advance_64>0);
        assert(!glyphs[7].heading && glyphs[7].x_64==0);
    }
    // 短题保留原栏，长题切换到完整栏宽。/ Keep short titles in their bay and expand long titles to the full column.
    layout.width=450;layout.height=500;layout.chapter_style=PN_CHAPTER_TYPEBLOCK;layout.chapter_align=1;
    assert(pn_text_seek(&reader,0)==PN_OK && pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK);
    assert(glyphs[0].heading==1 && glyphs[4].x_64==pn_chapter_row_insets(PN_CHAPTER_TYPEBLOCK,450,false).left*64);
    const uint8_t long_title[]="第三章 春风经过旧桥与河岸时我在渡口等一封远方的来信直到晚霞漫过江面再等到远山最后一束光照在帆船上才听见邮船靠岸的声音\n正文";
    m=(memory_t){long_title,sizeof long_title-1};source.size=m.size;
    pn_chapter_insets_t bay;
    for(unsigned design=PN_CHAPTER_DIAGONAL;design<PN_CHAPTER_STYLE_COUNT;design++){
        if(!pn_chapter_style_available(design))continue;
        layout.chapter_style=(uint8_t)design;
        assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK && pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK);
        bay=pn_chapter_row_insets(layout.chapter_style,layout.width,true);
        assert(glyphs[0].heading==PN_TXT_WIDE_HEADING && bay.left+bay.right<layout.width/10);
        size_t last=4;
        for(;last<page.count && glyphs[last].source.codepoint!=10;last++){
            pn_chapter_insets_t row=pn_chapter_flow_row(design,layout.width,glyphs[last].baseline-layout.ascent,layout.line_height);
            assert(glyphs[last].x_64>=row.left*64 && glyphs[last].x_64+glyphs[last].advance_64<=(layout.width-row.right)*64);
            if(pn_chapter_float(design,false) && (last==4 || glyphs[last-1].baseline!=glyphs[last].baseline))
                assert(glyphs[last].x_64==glyphs[4].x_64);
        }
        assert(last>4 && glyphs[last-1].baseline>glyphs[4].baseline && page.end==source.size);
    }
    layout.chapter_style=PN_CHAPTER_TYPEBLOCK;
    bay=pn_chapter_row_insets(layout.chapter_style,layout.width,true);
    // 超过识别窗口的题名跨页时保持栏位与字节顺序。/ Preserve the bay and source order beyond the recognition window and a page break.
    const uint8_t many[]="第55章 这狗腿是断了，但课还没完：机器狗从讲桌上迈出的第一步，又在黑板前迈出第二步，直到所有同学都看清楚了它的脚步才回到讲台，然后又沿着教室走了一圈再回到黑板前，用最后一行粉笔字写下这一堂课的全部经过\n正文";
    m=(memory_t){many,sizeof many-1};source.size=m.size;
    pn_press_geometry_t broad=pn_chapter_wide_plate(layout.chapter_style);
    pn_chapter_insets_t opening=pn_press_opening(&broad,layout.width,layout.ascent,layout.line_height);
    layout.height=opening.top+layout.line_height+opening.bottom;
    assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK);
    paragraph=true;uint64_t cursor=0;unsigned turns=0;
    while(cursor<source.size){
        assert(pn_text_paginate(&reader,&layout,&metrics,paragraph,&page)==PN_OK && page.begin==cursor && page.end>cursor);
        for(size_t i=0;i<page.count && glyphs[i].source.begin<sizeof many-1-6;i++)
            assert(glyphs[i].heading && glyphs[i].x_64>=bay.left*64);
        cursor=page.end;paragraph=page.next_paragraph_start;turns++;
    }
    assert(turns>1);layout.height=500;
    // 无编号题名仍在艺术留白中，保留原文字形。/ An unnumbered short title retains its live glyphs in the art plate.
    const uint8_t foreword[]="序言\n正文";
    m=(memory_t){foreword,sizeof foreword-1};source.size=m.size;layout.chapter_style=PN_CHAPTER_ENGRAVED_WAVE;
    assert(pn_text_open(&reader,&source,PN_TEXT_UTF8)==PN_OK && pn_text_paginate(&reader,&layout,&metrics,true,&page)==PN_OK);
    assert(glyphs[0].chapter_mark==PN_CHAPTER_PLAIN_START && glyphs[0].heading==1 && glyphs[0].advance_64>0);
    assert(glyphs[0].x_64==pn_chapter_row_insets(layout.chapter_style,layout.width,false).left*64);
    uint16_t serial=0;
    const uint32_t numbered[]={0x7b2c,0x4e8c,0x767e,0x96f6,0x4e09,0x7ae0,0xff1a,0x5c71};
    assert(pn_chapter_prefix(numbered,8,&serial)==7 && serial==205);
    assert(pn_chapter_prefix(numbered,6,&serial)==0 && serial==(205|PN_CHAPTER_KEEP_NUMBER));
    const uint32_t english[]={'C','h','a','p','t','e','r',' ', '1','2',':',' ','S'};
    assert(pn_chapter_prefix(english,13,&serial)==12 && serial==14);
    const uint32_t untitled[]={0x5e8f,0x8a00};
    assert(pn_chapter_prefix(untitled,2,&serial)==0 && serial==PN_CHAPTER_PLAIN_START);
    // 一对引号跨原文段落、翻页和冷启动，直引号使用同一配对规则。/ One pair spans source paragraphs, page turns, and cold starts, using the same rules for straight quotes.
    const char *dialogue[]={"“AA\nBB” CC","\"AA\nBB\" CC","“AA\nBB\nCC” DD"};
    for(unsigned i=0;i<sizeof dialogue/sizeof *dialogue;i++){
        memory_t sample={(const uint8_t *)dialogue[i],strlen(dialogue[i])};
        pn_text_source_t src={&sample,sample.size,read_at,NULL};
        pn_text_reader_t forward,cold;
        assert(pn_text_open(&forward,&src,PN_TEXT_UTF8)==PN_OK);
        pn_layout_t dialog_layout={.width=160,.height=14,.line_height=10,.ascent=8};
        pn_font_metrics_t dialog_metrics={.advance=advance,.quote_advance=advance,.quote_line_height=12,.quote_ascent=9};
        pn_page_glyph_t dialog_glyphs[32],cold_glyphs[32];
        pn_text_page_t dialog_page={.glyphs=dialog_glyphs,.capacity=32},cold_page={.glyphs=cold_glyphs,.capacity=32};
        assert(pn_text_paginate(&forward,&dialog_layout,&dialog_metrics,true,&dialog_page)==PN_OK);
        assert(!dialog_glyphs[0].quote && dialog_glyphs[1].quote && dialog_glyphs[2].quote);
        assert(pn_text_open(&cold,&src,PN_TEXT_UTF8)==PN_OK && pn_text_seek(&cold,dialog_page.end)==PN_OK);
        assert(pn_text_paginate(&forward,&dialog_layout,&dialog_metrics,true,&dialog_page)==PN_OK);
        assert(pn_text_paginate(&cold,&dialog_layout,&dialog_metrics,true,&cold_page)==PN_OK);
        assert(cold_page.end==dialog_page.end && cold_page.count==dialog_page.count && cold_glyphs[0].quote && cold_glyphs[1].quote && !cold_glyphs[2].quote);
        for(size_t j=0;j<cold_page.count;j++)
            assert(cold_glyphs[j].quote==dialog_glyphs[j].quote && cold_glyphs[j].baseline==dialog_glyphs[j].baseline);
    }
    puts("layout: source continuity, wrapping, tracking, heading rails and paged quotes passed");return 0;
}
