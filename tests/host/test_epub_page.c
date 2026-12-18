/* 事件分页、行度量与语义衔接。/ Event pagination, line metrics and semantic continuity. */
#include "pn_epub_page.h"
#include <assert.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
typedef struct {const char *xml;size_t pos;} input_t;
static pn_status_t read_input(void *ctx,uint8_t *out,size_t cap,size_t *n){input_t *i=ctx;size_t len=strlen(i->xml);*n=0;if(i->pos==len)return PN_EMPTY;if(cap>len-i->pos)cap=len-i->pos;memcpy(out,i->xml+i->pos,cap);*n=cap;i->pos+=cap;return PN_OK;}
static pn_status_t glyph(void *ctx,uint32_t cp,const pn_xhtml_style_t *style,pn_epub_metrics_t *m){(void)ctx;(void)cp;*m=(pn_epub_metrics_t){.advance_64=10*64,.ascent=12,.descent=3,.line_height=20,.pixels=16};if(style->heading)m->ascent=18;return PN_OK;}
static pn_status_t image(void *ctx,const char *path,int maxw,int maxh,int *w,int *h){(void)ctx;(void)path;(void)maxw;(void)maxh;*w=20;*h=30;return PN_OK;}
static pn_status_t wide_image(void *ctx,const char *path,int maxw,int maxh,int *w,int *h){(void)ctx;(void)path;(void)maxh;*w=maxw;*h=30;return PN_OK;}
static pn_status_t mixed_height(void *ctx,uint32_t cp,const pn_xhtml_style_t *style,pn_epub_metrics_t *m){(void)ctx;(void)style;*m=(pn_epub_metrics_t){.advance_64=10*64,.ascent=cp=='A'?16:3,.descent=cp=='A'?3:16,.line_height=19,.pixels=16};return PN_OK;}
static pn_status_t css_line_glyph(void *ctx,uint32_t cp,const pn_xhtml_style_t *style,pn_epub_metrics_t *m){
    pn_status_t status=glyph(ctx,cp,style,m);
    if(cp=='A')m->ascent=8;
    if(cp=='F')m->descent=6;
    if(style->length[2])m->line_height=21;
    return status;
}
static pn_status_t grid_glyph(void *ctx,uint32_t cp,const pn_xhtml_style_t *style,pn_epub_metrics_t *m){
    pn_status_t status=glyph(ctx,cp,style,m);
    if(cp=='W'){m->ascent=19;m->descent=6;}
    return status;
}
static pn_status_t punctuation_glyph(void *ctx,uint32_t cp,const pn_xhtml_style_t *style,pn_epub_metrics_t *m){
    pn_status_t status=glyph(ctx,cp,style,m);
    if(cp==0xff08)m->punct_ink=(pn_punct_box_t){6*64,9*64,10*64};
    else if(cp==0xff0c || cp==0x3002 || cp==0x300d)m->punct_ink=(pn_punct_box_t){64,3*64,10*64};
    return status;
}
static pn_status_t run(pn_pool_t *p,const char *xml,const pn_xhtml_position_t *start,pn_epub_page_t *page,int height){input_t i={xml,0};pn_xml_input_t input={&i,read_input};uint8_t salt[16]={1};pn_layout_t layout={.width=50,.height=height,.line_height=20,.ascent=12};pn_epub_measure_t measure={NULL,glyph,NULL,NULL};return pn_epub_page_input(p,&input,"OPS/a.xhtml",salt,start,&layout,&measure,page);}
typedef struct {unsigned text,quoted;} quote_counts_t;
static bool match_toc_title(void *ctx,const char *path,const uint32_t *cps,size_t n){
    (void)ctx;
    if(strcmp(path,"OPS/p.xhtml")!=0 || n!=3)return false;
    return cps[0]==0x98ce && cps[1]==0x9732 && cps[2]==0x523a; // 风露刺
}
static pn_status_t count_quote(void *ctx,const pn_xhtml_event_t *event){
    quote_counts_t *counts=ctx;
    if(event->kind==PN_XHTML_TEXT){counts->text++;if(event->style.quote)counts->quoted++;}
    return PN_OK;
}
// 组件超出一页时逐字核对连续性及横向边界。/ Check every glyph and horizontal bound across oversized components.
static void component_pages(void){
    const char *xml="<html xmlns='http://www.w3.org/1999/xhtml'><body>"
        "<div class='bc-chat'><div class='bc-chat-trailing'><p class='bc-chat-speaker'>A</p>"
        "<div class='bc-chat-bubble'><p>BCDEFGHIJKLMNOPQRSTUVWXYZ</p></div></div></div>"
        "<div class='bc-scene-liveMessages'><div class='bc-scene-live-header'>a<span>b</span></div>"
        "<div class='bc-scene-live-row'><span>cd</span>ef</div></div>"
        "<aside class='bc-notice'><div class='bc-component-body'><p>gh</p></div>"
        "<div class='bc-chat'><p>ij</p></div></aside><p class='bc-noticeFake'>k</p></body></html>";
    const char *expected="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijk";
    pn_pool_t pool;assert(!pn_pool_init(&pool,1024*1024,NULL,NULL,NULL));
    for(int enabled=0;enabled<2;enabled++){
        pn_epub_page_node_t nodes[80];pn_epub_page_t page={.nodes=nodes,.capacity=80};
        pn_layout_t layout={.width=200,.height=64,.line_height=20,.components=enabled};
        pn_epub_measure_t measure={NULL,glyph,NULL,NULL};uint8_t salt[16]={1};
        pn_xhtml_position_t start={0};size_t count=0;
        do{
            input_t data={xml,0};pn_xml_input_t input={&data,read_input};
            assert(!pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,count?&start:NULL,&layout,&measure,&page));
            assert(page.count);
            for(size_t i=0;i<page.count;i++){
                unsigned c=nodes[i].codepoint;
                assert(count<strlen(expected) && c==(unsigned)expected[count++]);
                unsigned role=c=='A'?PN_BC_NAME_R:c<='Z'?PN_BC_BUBBLE_R:c<='b'?PN_BC_HEADER:
                    c<='f'?PN_BC_PILL:c<='h'?PN_BC_NOTICE:0;
                assert(nodes[i].style.component==(enabled?role:0));
                if(enabled && c=='A')assert(nodes[i].x_64==166*64);
                assert(nodes[i].x_64>=0 && nodes[i].x_64+nodes[i].metrics.advance_64<=200*64);
            }
            start=page.next;
        }while(page.has_next);
        assert(count==strlen(expected) && !pool.used);
    }
}
static void publication_pages(void){
    pn_pool_t pool;assert(!pn_pool_init(&pool,1024*1024,NULL,NULL,NULL));
    pn_epub_page_node_t nodes[200];pn_epub_page_t page={.nodes=nodes,.capacity=200};
    const char *xml="<html xmlns='http://www.w3.org/1999/xhtml'><body>"
        "<p style='break-before:page;text-indent:0;margin-left:2px;letter-spacing:1px'>AB</p>"
        "<hr style='width:50%;border:2px solid'/><hr style='border:none'/>"
        "<p style='text-indent:-1em;page-break-after:always'>CDEFG</p><p>H</p></body></html>";
    assert(run(&pool,xml,NULL,&page,200)==PN_OK);
    assert(page.count==8 && page.has_next && nodes[0].x_64==128 && nodes[1].x_64==13*64);
    assert(nodes[2].style.rule==2 && nodes[2].metrics.advance_64==25*64 && nodes[3].x_64==0);
    pn_xhtml_position_t next=page.next;
    assert(run(&pool,xml,&next,&page,200)==PN_OK && page.count==1 && nodes[0].codepoint=='H');
    const char *table="<html xmlns='http://www.w3.org/1999/xhtml'><body><table>"
        "<thead><tr><th>A</th><th>B</th></tr></thead><tbody><tr><td>X</td><td>Y</td></tr>"
        "<tr><td rowspan='2'>Z</td><td>Q</td></tr><tr><td>R</td></tr><tr><td colspan='2'>W</td></tr>"
        "</tbody></table></body></html>";
    assert(run(&pool,table,NULL,&page,500)==PN_OK && page.count>8);
    assert(nodes[2].codepoint=='A' && nodes[3].codepoint==0xff1a && nodes[4].codepoint=='X');
    input_t input={table,0};pn_xml_input_t source={&input,read_input};uint8_t salt[16]={1};
    pn_layout_t layout={.width=200,.height=400,.line_height=20};
    pn_epub_measure_t metrics={NULL,glyph,NULL,NULL};
    assert(!pn_epub_page_input(&pool,&source,"a.xhtml",salt,NULL,&layout,&metrics,&page));
    assert(page.count==8 && nodes[0].baseline==nodes[1].baseline && nodes[2].baseline==nodes[3].baseline);
    assert(nodes[2].x_64<nodes[3].x_64 && nodes[6].style.cell==2 && nodes[7].style.span==2);
    layout.height=40;input.pos=0;
    assert(!pn_epub_page_input(&pool,&source,"a.xhtml",salt,NULL,&layout,&metrics,&page));
    assert(page.has_next && page.count==2);
    next=page.next;input.pos=0;
    assert(!pn_epub_page_input(&pool,&source,"a.xhtml",salt,&next,&layout,&metrics,&page));
    assert(page.count>=6 && nodes[0].codepoint=='A' && nodes[2].codepoint=='X' && nodes[5].codepoint=='Y');
    assert(nodes[2].baseline==nodes[5].baseline);
    const char *widow="<html xmlns='http://www.w3.org/1999/xhtml'><body><p style='widows:2;orphans:2'>一二三四五六七八九十一二三四五六</p></body></html>";
    assert(run(&pool,widow,NULL,&page,60)==PN_OK && page.has_next && page.count==10);
    next=page.next;
    assert(run(&pool,widow,&next,&page,60)==PN_OK && page.count==6 && !page.has_next);
    assert(!pool.used);
}
int main(void){
    publication_pages();
    component_pages();
    // 自有缓冲增长/复用/失败保留，固定调用方数组不得被接管。/ Owned growth/reuse/failure retention; never adopt fixed caller arrays.
    pn_pool_t owned_pool;assert(!pn_pool_init(&owned_pool,1024*1024,NULL,NULL,NULL));pn_epub_page_t owned={0};
    assert(!pn_epub_page_reserve(&owned,&owned_pool,1,0));
    assert(run(&owned_pool,"<html xmlns='http://www.w3.org/1999/xhtml'><body><p>ABCDEFGHIJKLMNOP</p></body></html>",NULL,&owned,80)==PN_OK && owned.count==16 && owned.capacity>=16);
    pn_epub_page_node_t *stable=owned.nodes;size_t allocated=owned_pool.memory[PN_MEM_LAYOUT].allocations;
    assert(run(&owned_pool,"<html xmlns='http://www.w3.org/1999/xhtml'><body><p>ABCDEFGHIJKLMNOP</p></body></html>",NULL,&owned,80)==PN_OK && owned.nodes==stable && owned_pool.memory[PN_MEM_LAYOUT].allocations==allocated+1);
    owned_pool.fail_at=owned_pool.attempts+1;assert(pn_epub_page_reserve(&owned,&owned_pool,32,0)==PN_NO_MEMORY && owned.nodes==stable && owned.count==16);owned_pool.fail_at=0;
    pn_epub_page_release(&owned);assert(!owned_pool.used && !owned_pool.live);
    const char *xml="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>ABCDEFGHIJKLMNOP</p></body></html>";
    pn_pool_t pool;assert(!pn_pool_init(&pool,1024*1024,NULL,NULL,NULL));pn_epub_page_node_t nodes[100];pn_epub_page_t page={.nodes=nodes,.capacity=100};
    assert(run(&pool,xml,NULL,&page,40)==PN_OK && page.valid && page.count==10 && page.has_next);
    assert(nodes[0].codepoint=='A' && nodes[5].codepoint=='F' && nodes[5].baseline==32);
    pn_xhtml_position_t next=page.next;assert(run(&pool,xml,&next,&page,40)==PN_OK && page.count==6 && !page.has_next && nodes[0].codepoint=='K');
    pn_xhtml_position_t begin=page.begin;assert(run(&pool,xml,&begin,&page,60)==PN_OK && nodes[0].codepoint=='K');
    const char *mixed="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>A<span><b>B</b></span>C</p></body></html>";
    assert(run(&pool,mixed,NULL,&page,40)==PN_OK && page.count==3 && nodes[2].position.element<nodes[1].position.element);
    begin=nodes[2].position;assert(run(&pool,mixed,&begin,&page,40)==PN_OK && page.count==1 && nodes[0].codepoint=='C');
    // 段落和锚点保序，直引号实体与弯引号走相同的配对路径。/ Preserve paragraph/anchor order and pair straight entities and curly marks alike.
    const char *dialogue[]={
        "<html xmlns='http://www.w3.org/1999/xhtml'><body><p>“A</p><p id='next'>B”C</p></body></html>",
        "<html xmlns='http://www.w3.org/1999/xhtml'><body><p>&quot;A</p><p id='next'>B&quot;C</p></body></html>"
    };
    for(unsigned i=0;i<sizeof dialogue/sizeof *dialogue;i++){
        assert(run(&pool,dialogue[i],NULL,&page,100)==PN_OK && page.count==5);
        assert(!nodes[0].style.quote && nodes[1].style.quote && nodes[2].style.quote && !nodes[3].style.quote && !nodes[4].style.quote);
        pn_xhtml_position_t middle=nodes[2].position;
        assert(run(&pool,dialogue[i],&middle,&page,80)==PN_OK && nodes[0].codepoint=='B' && nodes[0].style.quote);
    }
    // 长引文超过内联容量后，完整重放带 ID 的后续段落。/ Long quotations grow past inline capacity and replay later paragraphs with IDs.
    char long_quote[512];
    int long_size=snprintf(long_quote,sizeof long_quote,
        "<html xmlns='http://www.w3.org/1999/xhtml'><body><p>“%0150d</p><p id='next'>%0150d”</p><p>END</p></body></html>",0,0);
    assert(long_size>0 && (size_t)long_size<sizeof long_quote);
    input_t quote_source={long_quote,0};pn_xml_input_t quote_input={&quote_source,read_input};
    uint8_t quote_salt[16]={1};pn_xhtml_stats_t quote_stats;quote_counts_t counts={0};
    assert(pn_xhtml_parse_input(&pool,&quote_input,"OPS/a.xhtml",quote_salt,count_quote,&counts,&quote_stats)==PN_OK);
    assert(counts.text==305 && counts.quoted==300 && quote_stats.anchors==1 && !pool.used);
    const char *quoted="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>“A<em>B</em>C”D</p><p>“E</p><p><q>F</q></p><blockquote><p>G</p></blockquote></body></html>";
    assert(run(&pool,quoted,NULL,&page,240)==PN_OK && page.count==10);
    assert(!nodes[0].style.quote && nodes[1].style.quote && nodes[2].style.quote && nodes[2].style.italic && nodes[3].style.quote);
    assert(!nodes[4].style.quote && !nodes[5].style.quote && !nodes[6].style.quote && !nodes[7].style.quote);
    assert(nodes[8].style.quote && nodes[9].style.quote);
    begin=nodes[2].position;
    assert(run(&pool,quoted,&begin,&page,40)==PN_OK && nodes[0].codepoint=='B' && nodes[0].style.quote);
    assert(run(&pool,"<html xmlns='http://www.w3.org/1999/xhtml'><body><img src='a.png'/></body></html>",NULL,&page,40)==PN_UNSUPPORTED && !page.valid && !page.count);
    input_t input_data={"<html xmlns='http://www.w3.org/1999/xhtml'><body><p>A<img src='a.png'/>B</p></body></html>",0};pn_xml_input_t input={&input_data,read_input};uint8_t salt[16]={1};pn_layout_t layout={.width=50,.height=40,.line_height=20,.ascent=12};pn_epub_measure_t measures={NULL,glyph,image,NULL};pn_epub_page_image_t images[2];page.images=images;page.image_capacity=2;
    assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&layout,&measures,&page)==PN_OK && page.count==3 && page.image_count==1 && nodes[0].baseline==30 && nodes[2].baseline==30);
    assert(!strcmp(images[0].path,"OPS/a.png") && nodes[1].image_index==0);
    {
        char packed[1024]="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>";
        for(unsigned i=0;i<PN_EPUB_PAGE_IMAGES_MAX;i++)strcat(packed,"<img src='a.png'/>");
        strcat(packed,"<img src='last.png'/>Z</p></body></html>");
        pn_layout_t roomy=layout;
        roomy.width=600;
        roomy.height=160;
        pn_epub_page_t split={0};
        assert(pn_epub_page_reserve(&split,&pool,32,0)==PN_OK);
        input_data=(input_t){packed,0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&roomy,&measures,&split)==PN_OK);
        assert(split.valid && split.image_count==PN_EPUB_PAGE_IMAGES_MAX && split.has_next);
        assert(split.nodes[split.count-1].baseline>0);
        pn_xhtml_position_t image_at=split.next;
        input_data.pos=0;
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,&image_at,&roomy,&measures,&split)==PN_OK);
        assert(split.valid && !split.has_next && split.image_count==1 && split.count==2);
        assert(!strcmp(split.images[0].path,"OPS/last.png") && split.nodes[1].codepoint=='Z');
        pn_epub_page_release(&split);
    }
    for(unsigned design=PN_CHAPTER_DIAGONAL;design<PN_CHAPTER_STYLE_COUNT;design++){
        if(!pn_chapter_style_available(design))continue;
        input_data=(input_t){"<html xmlns='http://www.w3.org/1999/xhtml'><body><h2>山中来信山中来信</h2><h3>续</h3><p>A</p></body></html>",0};
        pn_layout_t decorated=layout;decorated.height=240;decorated.chapter_style=(uint8_t)design;decorated.chapter_align=3;
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&decorated,&measures,&page)==PN_OK && page.count==10);
        pn_chapter_insets_t inset=pn_chapter_insets(design,decorated.width);
        for(size_t i=0;i<8;i++)assert(nodes[i].style.heading && nodes[i].x_64>=inset.left*64 && nodes[i].x_64+nodes[i].metrics.advance_64<=(50-inset.right)*64);
        assert(nodes[0].heading_start && !nodes[7].heading_start && nodes[7].baseline>nodes[0].baseline);
        assert(nodes[8].heading_start && nodes[8].style.heading && !nodes[9].style.heading && nodes[9].x_64==0);
    }
    {
        pn_layout_t decorated=layout;decorated.width=64;decorated.height=260;decorated.chapter_style=PN_CHAPTER_RIDGE;
        input_data=(input_t){"<html xmlns='http://www.w3.org/1999/xhtml'><body><h2>第二百零三章 <em>山中来信</em></h2><h3>序言</h3></body></html>",0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&decorated,&measures,&page)==PN_OK && page.count==13);
        assert(nodes[0].chapter_mark==205 && nodes[7].codepoint==0x5c71);
        for(size_t i=0;i<7;i++)assert(pn_chapter_hidden(nodes[i].chapter_mark) && !nodes[i].metrics.advance_64 && nodes[i].baseline==nodes[7].baseline);
        assert(!nodes[7].chapter_mark && nodes[7].style.italic && nodes[11].chapter_mark==PN_CHAPTER_PLAIN_START);
    }
    {
        pn_layout_t press=layout;press.width=450;press.height=500;press.chapter_align=1;press.chapter_style=PN_CHAPTER_TYPEBLOCK;
        input_data=(input_t){"<html xmlns='http://www.w3.org/1999/xhtml'><body><h2>第三章 渡口</h2></body></html>",0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&press,&measures,&page)==PN_OK);
        assert(nodes[4].x_64==pn_chapter_row_insets(PN_CHAPTER_TYPEBLOCK,450,false).left*64);
        input_data=(input_t){"<html xmlns='http://www.w3.org/1999/xhtml'><body><h2>第三章 春风经过旧桥与河岸时我在渡口等一封远方的来信直到晚霞漫过江面再等到远山最后一束光照在帆船上才听见邮船靠岸的声音</h2></body></html>",0};
        for(unsigned design=PN_CHAPTER_DIAGONAL;design<PN_CHAPTER_STYLE_COUNT;design++){
            if(!pn_chapter_style_available(design))continue;
            press.chapter_style=(uint8_t)design;input_data.pos=0;
            assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&press,&measures,&page)==PN_OK);
            pn_chapter_insets_t bay=pn_chapter_row_insets(press.chapter_style,press.width,true);
            assert(nodes[0].wide_heading && bay.left+bay.right<press.width/10);
            assert(!nodes[0].metrics.advance_64 && page.count>5 && nodes[page.count-1].baseline>nodes[4].baseline);
            for(size_t i=4;i<page.count && nodes[i].style.heading;i++){
                pn_chapter_insets_t row=pn_chapter_flow_row(design,press.width,nodes[i].baseline-18,21);
                assert(nodes[i].x_64>=row.left*64 && nodes[i].x_64+nodes[i].metrics.advance_64<=(press.width-row.right)*64);
                if(pn_chapter_float(design,false) && (i==4 || nodes[i-1].baseline!=nodes[i].baseline))
                    assert(nodes[i].x_64==nodes[4].x_64);
            }
        }
        press.chapter_style=PN_CHAPTER_ENGRAVED_WAVE;
        input_data=(input_t){"<html xmlns='http://www.w3.org/1999/xhtml'><body><h2>序言</h2></body></html>",0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&press,&measures,&page)==PN_OK && page.count==2);
        assert(nodes[0].chapter_mark==PN_CHAPTER_PLAIN_START && nodes[0].metrics.advance_64>0);
        assert(nodes[0].x_64==pn_chapter_row_insets(press.chapter_style,press.width,false).left*64);
    }
    // 满宽段首图片必须为首行缩进留位置，否则冷上一页会卡在此页。/ A full-width paragraph image must reserve first-line indent, or cold previous turns get stuck here.
    input_data=(input_t){"<html xmlns='http://www.w3.org/1999/xhtml'><body><p><img src='a.png'/></p></body></html>",0};measures.image=wide_image;layout.indent=12;
    assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&layout,&measures,&page)==PN_OK && page.count==1 && images[0].width==38 && nodes[0].x_64==12*64);
    measures.image=image;layout.indent=0;
    // 尺寸、继承对齐与重排锚点。/ Sizing, inherited alignment and reflow anchors.
    input_data=(input_t){"<html xmlns='http://www.w3.org/1999/xhtml'><body><div style='text-align:right'><img style='width:20%;max-height:12px' src='a.png'/></div><p>A</p></body></html>",0};
    assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&layout,&measures,&page)==PN_OK);
    assert(page.count==2 && images[0].width==8 && images[0].height==12 && nodes[0].x_64==42*64);
    begin=page.begin;input_data.pos=0;
    assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,&begin,&layout,&measures,&page)==PN_OK && nodes[0].x_64==42*64);
    input_data=(input_t){"<html xmlns='http://www.w3.org/1999/xhtml'><body><div style='width:1px;text-align:center'><img style='width:20%;width:bad;max-width:6px !important;max-width:50px' src='a.png'/></div></body></html>",0};
    assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&layout,&measures,&page)==PN_OK && images[0].width==6 && images[0].height==9 && nodes[0].x_64==22*64);
    input_data=(input_t){"<html xmlns='http://www.w3.org/1999/xhtml'><body><p>ABCDEF</p></body></html>",0};layout.letter_spacing_64=2*64;
    assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&layout,&measures,&page)==PN_OK && nodes[1].x_64==12*64 && nodes[4].x_64==0);
    layout.letter_spacing_64=0;
    input_data=(input_t){"<html xmlns='http://www.w3.org/1999/xhtml'><body><p>AB</p></body></html>",0};layout.height=20;measures.glyph=mixed_height;
    assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&layout,&measures,&page)==PN_LIMIT && !page.valid && !page.count);
    page.capacity=1;assert(run(&pool,xml,NULL,&page,40)==PN_LIMIT && !page.valid && !page.count);page.capacity=100;
    const char *punct="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>ABCDE，FG</p></body></html>";
    // 一整行恰好放下英文单词时，禁则不能从词尾拆一个字母。/ Never split off the final letter of a word that exactly fills the row.
    assert(run(&pool,punct,NULL,&page,20)==PN_OK && page.count==5 && page.has_next && page.next.offset==5);
    next=page.next;assert(run(&pool,punct,&next,&page,20)==PN_OK && page.count==3 && nodes[0].codepoint==0xff0c);
    punct="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>ABCD中，FG</p></body></html>";
    assert(run(&pool,punct,NULL,&page,20)==PN_OK && page.count==4 && page.has_next && page.next.offset==4);
    next=page.next;assert(run(&pool,punct,&next,&page,20)==PN_OK && page.count==4 && nodes[0].codepoint==0x4e2d && nodes[1].codepoint==0xff0c);
    // 满页行距不因行内小图改变；源左对齐保留行尾余量。/ An inline icon does not redistribute page slack; explicit left alignment keeps the trailing space.
    {
        const char *rows="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>山山山山山山山<img src='a.png' style='width:4px;height:4px'/>山山山山山山山山山山山</p></body></html>";
        layout=(pn_layout_t){.width=40,.height=94,.line_height=20,.ascent=12};
        input_data=(input_t){rows,0};measures.glyph=glyph;measures.image=image;
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&layout,&measures,&page)==PN_OK && page.has_next && page.image_count==1);
        int last=nodes[0].baseline;
        for(size_t i=1;i<page.count;i++)if(nodes[i].baseline!=last){assert(nodes[i].baseline==last+20);last=nodes[i].baseline;}
        const char *aligned[]={
            "<html xmlns='http://www.w3.org/1999/xhtml'><body><div style='text-align:left'><p>山山山山</p></div></body></html>",
            "<html xmlns='http://www.w3.org/1999/xhtml'><body><div style='text-align:justify'><p>山山山山</p></div></body></html>"
        };
        layout.width=34;
        for(size_t i=0;i<2;i++){
            input_data=(input_t){aligned[i],0};
            assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&layout,&measures,&page)==PN_OK && page.count==4);
            assert(nodes[2].x_64==(i?24:20)*64 && nodes[3].x_64==0);
        }
    }
    // 高字形和段距过后恢复正文网格，下一页使用同一起点。/ Restore the body grid after tall glyphs and paragraph gaps, using the same origin on the next page.
    {
        const char *grid="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>山山</p><p>山山</p><p>W</p><p>山山山山山山山山山山山山山山山山</p><p>山山</p><p>山山</p></body></html>";
        const pn_layout_t gl={.width=40,.height=110,.line_height=20,.ascent=13,.paragraph_gap=9,.baseline_grid=true};
        const pn_epub_measure_t gm={NULL,grid_glyph,NULL,NULL};
        pn_xhtml_position_t at;unsigned pages=0,seen=0;
        do{
            input_data=(input_t){grid,0};
            assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,pages?&at:NULL,&gl,&gm,&page)==PN_OK);
            assert(page.count && pages<6);
            for(size_t i=0;i<page.count;i++){
                if(nodes[i].codepoint==0x5c71){assert(nodes[i].baseline%20==13);seen++;}
                else assert(nodes[i].codepoint=='W' && nodes[i].baseline==59);
            }
            if(!pages)assert(nodes[0].baseline==13 && nodes[2].baseline==33);
            at=page.next;pages++;
        }while(page.has_next);
        assert(pages>=2 && seen==24);
    }
    // 先压缩、必要时悬挂；行首禁则及墨迹留白保持。/ Trim first, hang as needed, and preserve line breaking and balanced ink.
    {
        const char *punct="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>山山，海</p></body></html>";
        pn_layout_t cl={.width=20,.height=60,.line_height=20,.ascent=12,.baseline_grid=true,
            .punctuation_spacing=true,.balance_body=true,.hanging_margin=8};
        const pn_epub_measure_t cm={NULL,punctuation_glyph,NULL,NULL};
        input_data=(input_t){punct,0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&cl,&cm,&page)==PN_OK && page.count==4);
        assert(nodes[2].x_64==20*64 && nodes[2].baseline==nodes[1].baseline);
        assert(nodes[3].baseline-nodes[0].baseline==20);
        assert(nodes[0].baseline==12); // one unused row
        cl.hanging_margin=0;
        input_data=(input_t){punct,0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&cl,&cm,&page)==PN_OK && page.count==4);
        assert(nodes[1].baseline==nodes[2].baseline && nodes[0].baseline<nodes[1].baseline);
        cl.width=25;
        input_data=(input_t){punct,0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&cl,&cm,&page)==PN_OK && page.count==4);
        assert(nodes[2].baseline==nodes[0].baseline && nodes[2].x_64+nodes[2].metrics.punct_ink.end<=25*64);
        cl.width=70;
        input_data=(input_t){"<html xmlns='http://www.w3.org/1999/xhtml'><body><p>（山。<b>」</b>（海</p></body></html>",0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&cl,&cm,&page)==PN_OK && page.count==6);
        assert(nodes[0].x_64==-5*64 && nodes[1].x_64==5*64);
        assert(nodes[2].x_64==15*64 && nodes[3].x_64==20*64 && nodes[4].x_64==25*64);
    }
    // A CSS height just above the reader pitch must not round to two rows.
    {
        const char *sample="<html xmlns='http://www.w3.org/1999/xhtml'><body style='line-height:1.7'><p>ABCDEF</p></body></html>";
        pn_layout_t body={.width=20,.height=100,.line_height=20,.ascent=12,.baseline_grid=true};
        const pn_epub_measure_t metrics={NULL,css_line_glyph,NULL,NULL};
        for(unsigned mode=0;mode<3;mode++){
            body.simple_epub=mode==1;
            body.baseline_grid=mode!=2;
            input_data=(input_t){sample,0};
            assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&body,&metrics,&page)==PN_OK);
            assert(page.count==6 && nodes[2].baseline-nodes[0].baseline==(mode==2?21:20));
        }
    }
    // A short final page with different ink bounds must keep the first baseline.
    {
        const char *sample="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>ABCDEF</p></body></html>";
        pn_layout_t body={.width=20,.height=47,.line_height=20,.ascent=12,.baseline_grid=true,.balance_body=true};
        const pn_epub_measure_t metrics={NULL,css_line_glyph,NULL,NULL};
        input_data=(input_t){sample,0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&body,&metrics,&page)==PN_OK);
        assert(page.has_next && nodes[0].baseline==12 && nodes[2].baseline==32);
        pn_xhtml_position_t resume=page.next;
        input_data=(input_t){sample,0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,&resume,&body,&metrics,&page)==PN_OK);
        assert(!page.has_next && nodes[0].codepoint=='E' && nodes[0].baseline==12);
    }
    // Two-line signature moves as a unit, with the same first baseline on short and full pages.
    {
        pn_layout_t body={.width=80,.height=60,.line_height=20,.ascent=12,.baseline_grid=true,.balance_body=true};
        const pn_epub_measure_t m={NULL,glyph,NULL,NULL};
        const char *cases[]={
            "<html xmlns='http://www.w3.org/1999/xhtml'><body><p>A</p><p>B</p><div style='break-inside:avoid;text-align:right'><p>C</p><p>D</p></div></body></html>",
            "<html xmlns='http://www.w3.org/1999/xhtml'><body><p>A</p><p>B</p><div style='page-break-inside:avoid;text-align:right'><p>C</p><p>D</p></div></body></html>"};
        for(size_t i=0;i<2;i++){
            input_data=(input_t){cases[i],0};
            assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&body,&m,&page)==PN_OK);
            assert(page.count==2 && page.has_next && nodes[0].baseline==12);
            pn_xhtml_position_t resume=page.next;
            input_data=(input_t){cases[i],0};
            assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,&resume,&body,&m,&page)==PN_OK);
            assert(page.count==2 && !page.has_next && nodes[0].codepoint=='C' && nodes[1].codepoint=='D');
            assert(nodes[0].baseline==12 && nodes[1].baseline==32 && nodes[1].x_64==70*64);
        }
        const pn_epub_measure_t illustrated={NULL,glyph,image,NULL};
        input_data=(input_t){"<html xmlns='http://www.w3.org/1999/xhtml'><body><img src='cover.jpg'/></body></html>",0};
        body.height=120;
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&body,&illustrated,&page)==PN_OK);
        assert(page.image_count==1 && page.count==1 && nodes[0].baseline==75);
        body.height=60;
        const char *long_block="<html xmlns='http://www.w3.org/1999/xhtml'><body><div style='break-inside:avoid'><p>A</p><p>B</p><p>C</p><p>D</p></div></body></html>";
        input_data=(input_t){long_block,0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&body,&m,&page)==PN_OK);
        assert(page.count==3 && page.has_next && nodes[0].baseline==12);
        pn_xhtml_position_t resume=page.next;
        input_data=(input_t){long_block,0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,&resume,&body,&m,&page)==PN_OK);
        assert(page.count==1 && nodes[0].baseline==12 && !page.has_next);
    }
    const char *later_bad="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>ABCDEFGHIJKLMN</p><p>broken</body></html>";
    assert(run(&pool,later_bad,NULL,&page,20)==PN_CORRUPT && !page.valid && !page.count);
    pn_pool_t baseline;assert(!pn_pool_init(&baseline,1024*1024,NULL,NULL,NULL));assert(run(&baseline,xml,NULL,&page,40)==PN_OK);size_t attempts=baseline.attempts;
    for(size_t i=1;i<=attempts;i++){pn_pool_t p;assert(!pn_pool_init(&p,1024*1024,NULL,NULL,NULL));p.fail_at=i;(void)run(&p,xml,NULL,&page,40);assert(!p.used && !p.live && !page.valid && !page.count);}
    // 两端对齐：自动折行中文行贴齐右边距，段末/居中/标题/预格式化行不拉伸。
    // Full justification: wrapped CJK rows align flush right; last/centered/heading/preformatted rows stay unstretched.
    {const char *jxml="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>\xe4\xb8\xad\xe6\x96\x87\xe6\x8e\x92\xe7\x89\x88\xe6\xb5\x8b\xe8\xaf\x95</p></body></html>";
     input_data=(input_t){jxml,0};measures.glyph=glyph;layout=(pn_layout_t){.width=54,.height=60,.line_height=20,.ascent=12};
     assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&layout,&measures,&page)==PN_OK && page.count==6);
     assert(nodes[0].x_64==0 && nodes[4].x_64+10*64==54*64 && nodes[5].x_64==0);
     const char *cxml="<html xmlns='http://www.w3.org/1999/xhtml'><body><p style='text-align:center'>\xe4\xb8\xad\xe6\x96\x87\xe6\x8e\x92\xe7\x89\x88\xe6\xb5\x8b\xe8\xaf\x95</p></body></html>";
     input_data=(input_t){cxml,0};
     assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&layout,&measures,&page)==PN_OK && page.count==6);
     assert(nodes[0].x_64==2*64 && nodes[4].x_64==42*64);}
    // 启用章节标题样式时，无<h1>标签的<p>章名与目录匹配标题均自动提升为标题；默认样式与目录链接保持正文不变。
    // With chapter styling enabled, non-<h1> chapter paragraphs and TOC-matched titles promote to headings; default style and TOC links stay plain body.
    {
        const char *pxml="<html xmlns='http://www.w3.org/1999/xhtml'><body><p>第一章 初遇</p><p>正文内容</p><p>风露刺</p><p><a href='b.xhtml#c2'>第二章 链接</a></p><ul><li>第三章 列表项</li></ul><p>第二章 归途</p></body></html>";
        pn_layout_t plain={.width=120,.height=400,.line_height=20,.ascent=12};
        pn_epub_measure_t tm={NULL,glyph,image,match_toc_title};
        input_data=(input_t){pxml,0};
        assert(pn_epub_page_input(&pool,&input,"OPS/p.xhtml",salt,NULL,&plain,&tm,&page)==PN_OK && page.count>10);
        for(size_t i=0;i<page.count;i++)assert(!nodes[i].style.heading);
        pn_layout_t styled=plain;styled.chapter_style=PN_CHAPTER_RAIL;styled.chapter_style_txt=true;
        input_data=(input_t){pxml,0};
        assert(pn_epub_page_input(&pool,&input,"OPS/p.xhtml",salt,NULL,&styled,&tm,&page)==PN_OK);
        unsigned heading_starts=0;bool saw_body=false,saw_link_body=false,saw_toc_heading=false;
        for(size_t i=0;i<page.count;i++){
            if(nodes[i].style.heading && nodes[i].heading_start)heading_starts++;
            if(nodes[i].codepoint==0x6b63)saw_body=!nodes[i].style.heading; // 正
            if(nodes[i].codepoint==0x94fe)saw_link_body=!nodes[i].style.heading; // 链
            if(nodes[i].codepoint==0x98ce && nodes[i].style.heading && nodes[i].heading_start)saw_toc_heading=true; // 风
        }
        assert(heading_starts==3 && saw_body && saw_link_body && saw_toc_heading);
        // 标题内含前导装饰图标时，紧随其后的首字仍保留 heading_start。/ Leading inline image inside <h1> must not steal heading_start from the title text.
        const char *ixml="<html xmlns='http://www.w3.org/1999/xhtml'><body><h1><img src='a.png'/>第一章</h1></body></html>";
        input_data=(input_t){ixml,0};
        assert(pn_epub_page_input(&pool,&input,"OPS/a.xhtml",salt,NULL,&styled,&tm,&page)==PN_OK && page.count==4);
        assert(nodes[0].image_index==0 && !nodes[0].heading_start && nodes[1].style.heading && nodes[1].heading_start);
    }
    assert(!pool.used && !pool.live);puts("epub_page: page continuity, justification, exact semantic resume and image capability errors passed");return 0;
}
