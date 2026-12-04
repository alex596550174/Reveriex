/* SPDX-License-Identifier: Apache-2.0
 * TXT 与 EPUB 正文断行、单行页续排对照。 / Compare TXT and EPUB wrapping and single-line page continuation. */
#include "pn_epub_page.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *text,*markup,*first_line;
    int width,indent;
    bool oversized;
} sample_t;

static pn_status_t read_text(void *ctx,uint64_t at,uint8_t *out,size_t cap,size_t *used){
    const char *text=ctx;size_t left=strlen(text)-(size_t)at;
    *used=left<cap?left:cap;memcpy(out,text+at,*used);return PN_OK;
}
static pn_text_reader_t reader_for(const char *text){
    pn_text_source_t src={(void *)text,strlen(text),read_text,NULL};
    pn_text_reader_t reader;assert(pn_text_open(&reader,&src,PN_TEXT_UTF8)==PN_OK);return reader;
}
static pn_status_t read_xml(void *ctx,uint8_t *out,size_t cap,size_t *used){
    const char **text=ctx;size_t left=strlen(*text);
    *used=left<cap?left:cap;memcpy(out,*text,*used);*text+=*used;return *used?PN_OK:PN_EMPTY;
}
static pn_status_t advance(void *ctx,uint32_t cp,int32_t *out){
    (void)ctx;*out=(cp<128?5:10)*64;return PN_OK;
}
static pn_status_t measure(void *ctx,uint32_t cp,const pn_xhtml_style_t *style,pn_epub_metrics_t *out){
    (void)style;*out=(pn_epub_metrics_t){.ascent=12,.descent=3,.line_height=20,.pixels=16};
    return advance(ctx,cp,&out->advance_64);
}
static void verify(const sample_t *sample,bool epub,int height){
    pn_text_reader_t input=reader_for(sample->text),expected=input;
    pn_layout_t layout={.width=sample->width,.height=height,.line_height=20,.ascent=12,.indent=sample->indent};
    pn_pool_t pool;assert(pn_pool_init(&pool,1024*1024,NULL,NULL,NULL)==PN_OK);
    char xml[768];snprintf(xml,sizeof xml,"<html xmlns='http://www.w3.org/1999/xhtml'><body><p>%s</p></body></html>",sample->markup?sample->markup:sample->text);
    pn_xhtml_position_t anchor={0};bool more=true,paragraph=true;size_t lines=0;
    uint32_t previous=0;
    while(more){
        pn_page_glyph_t glyphs[80];pn_text_page_t txt={.glyphs=glyphs,.capacity=80};
        pn_epub_page_node_t nodes[80];pn_epub_page_t page={.nodes=nodes,.capacity=80};
        size_t count;
        if(epub){
            const char *cursor=xml;pn_xml_input_t source={&cursor,read_xml};
            pn_epub_measure_t metrics={.glyph=measure};uint8_t salt[16]={1};
            assert(pn_epub_page_input(&pool,&source,"OPS/test.xhtml",salt,lines?&anchor:NULL,&layout,&metrics,&page)==PN_OK);
            more=page.has_next;anchor=page.next;count=page.count;
        }else{
            pn_font_metrics_t metrics={.advance=advance};
            assert(pn_text_paginate(&input,&layout,&metrics,paragraph,&txt)==PN_OK);
            more=input.cursor<input.source.size;paragraph=txt.next_paragraph_start;count=txt.count;
        }
        assert(count>0);int baseline=-1;
        for(size_t i=0;i<count;i++){
            uint32_t cp=epub?nodes[i].codepoint:glyphs[i].source.codepoint;
            int y=epub?nodes[i].baseline:glyphs[i].baseline;
            if(y!=baseline){
                if(lines==1)assert(expected.cursor==strlen(sample->first_line));
                if(!sample->oversized)assert(!(pn_layout_word_char(previous) && pn_layout_word_char(cp)));
                lines++;baseline=y;
            }
            pn_text_char_t ch;assert(pn_text_next(&expected,&ch)==PN_OK && ch.codepoint==cp);
            previous=cp;
        }
    }
    assert(lines>=2 && expected.cursor==strlen(sample->text) && !pool.used);
}
int main(void){
    const sample_t samples[]={
        {"“哈？ 你听听你说的是人话吗？”林向南冷笑出声。",NULL,"“哈？ 你听听你说的",120,20,false},
        {"“哈？你听听你说的是人话吗？”林向南冷笑出声。",NULL,"“哈？你听听你说的是",120,20,false},
        {"“哈？　你听听你说的是人话吗？”林向南冷笑出声。",NULL,"“哈？　你听听你说的",120,20,false},
        {"Read blue skies","Read <em>bl</em>ue skies","Read ",35,0,false},
        {"Hello world",NULL,"Hello ",25,0,false},
        {"今天 用PicoNano阅读",NULL,"今天 用",60,0,false},
        {"我说 don't stop",NULL,"我说 ",43,0,false},
        {"We can’t go",NULL,"We ",35,0,false},
        {"a well-known plan",NULL,"a ",55,0,false},
        {"abcdefghijklmnop",NULL,"abcde",25,0,true}
    };
    for(size_t i=0;i<sizeof samples/sizeof *samples;i++)for(unsigned epub=0;epub<2;epub++){
        verify(&samples[i],epub,200);verify(&samples[i],epub,20);
    }
    return 0;
}
