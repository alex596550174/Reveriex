/* SPDX-License-Identifier: Apache-2.0
 * Read-only acceptance probe. Never persist text, font streams or reading state. */
#include "pn_epub_page.h"
#include "pn_text_file.h"
#include "pn_font_chain.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
typedef struct {pn_font_t font;uint8_t *data;size_t size;uint16_t ref;} book_face_t;
typedef struct {pn_pool_t *pool;pn_epub_t epub;book_face_t faces[2];pn_font_t primary;} app_t;
static pn_font_t *body(app_t *a){return &a->primary;}
#include "../../components/pn_reader/pn_book_face.inc"
static const uint8_t salt[16]={1};
static unsigned faces,cells,styles,rare,misses;
static pn_font_chain_t chain;
static pn_status_t inspect(void *ctx,const pn_xhtml_event_t *e){
    app_t *a=ctx;
    if(e->kind!=PN_XHTML_TEXT)return PN_OK;
    if(e->style.cell)cells++;
    if(e->style.length[0] && e->style.align==PN_XHTML_ALIGN_RIGHT)styles++;
    if(e->style.book_face){
        faces++;
        chain.embedded=book_face(a,e->style.book_face,e->codepoint);
        pn_font_choice_t choice;
        pn_status_t st=pn_font_chain_choose(&chain,e->codepoint,&choice);
        if(st==PN_OK && choice.font==chain.embedded)rare++;
        if(st!=PN_OK){misses++;if(getenv("RV_COORD"))printf("miss U+%04X\n",e->codepoint);}
        chain.embedded=NULL;
    }
    return PN_OK;
}
static pn_status_t measure(void *ctx,uint32_t cp,const pn_xhtml_style_t *s,pn_epub_metrics_t *m){
    app_t *a=ctx;pn_font_choice_t c;int px=a->primary.pixels;
    chain.embedded=book_face(a,s->book_face,cp);
    pn_status_t st=pn_font_chain_choose(&chain,cp,&c);chain.embedded=NULL;
    *m=(pn_epub_metrics_t){.advance_64=st==PN_OK?c.advance_64:64*px,.pixels=px,.ascent=px,.descent=px/4,.line_height=px*8/5};
    return st==PN_EMPTY?PN_OK:st;
}
static pn_status_t picture(void *ctx,const char *path,int w,int h,int *x,int *y){
    (void)ctx;(void)path;*x=w;*y=h/2;return PN_OK;
}
int main(int argc,char **argv){
    assert(argc>=3);setbuf(stdout,NULL);pn_pool_t pool;assert(!pn_pool_init(&pool,6u*1024u*1024u,NULL,NULL,NULL));
    pn_media_t media;pn_media_init(&media);pn_media_lease_t lease={0};pn_text_file_t file={0};pn_text_source_t source;
    assert(!pn_media_attach(&media,1) && !pn_media_acquire(&media,PN_MEDIA_READ,&lease) && !pn_text_file_open(&file,&media,&lease,argv[1],&source));
    pn_zip_t zip={0};app_t a={.pool=&pool};
    assert(!pn_zip_open(&zip,&pool,&source) && !pn_epub_open(&a.epub,&pool,&zip,salt));
    pn_text_source_t resident=pn_font_reading_source();
    assert(!pn_font_open(&a.primary,&pool,&resident,30));
    if(getenv("RV_FONT"))assert(!pn_font_full_open(&pool,&media,getenv("RV_FONT")));
    assert(!pn_font_chain_init(&chain,&pool,&a.primary,NULL));
    for(int i=2;i<argc;i++){
        char *id=strchr(argv[i],'#');if(id)*id++=0;
        if(id){
            pn_note_content_t note={0};pn_xhtml_footnote_info_t info={0};
            assert(!pn_xhtml_note_read(&pool,&a.epub,argv[i],id,salt,&note,&info));
            assert(info.found && !info.truncated && note.text && *note.text);
            size_t n=strlen(note.text);printf("note %s bytes=%zu runs=%zu\n",id,n,note.count);
            if(getenv("RV_VERIFY_TAIL")){const char *tail=getenv("RV_VERIFY_TAIL");assert(strlen(tail)<=n && !strcmp(note.text+n-strlen(tail),tail));}
            pn_note_clear(&note);continue;
        }
        pn_xhtml_stats_t stats;assert(!pn_xhtml_parse(&pool,&a.epub,argv[i],salt,inspect,&a,&stats));
        if(getenv("RV_SCAN"))continue;
        for(unsigned k=0;k<3;k++){
            int widths[]={604,1100,284},heights[]={1080,580,980},sizes[]={30,34,24};
            assert(!pn_font_size(&a.primary,sizes[k]));
            pn_layout_t l={.width=widths[k],.height=heights[k],.line_height=sizes[k]*8/5,.indent=2*sizes[k]};
            pn_epub_measure_t m={&a,measure,picture,NULL};
            pn_epub_page_t page={0};assert(!pn_epub_page_reserve(&page,&pool,128,2));
            pn_xhtml_position_t pos={0};size_t pages=0,total=0;uint64_t last=0;
            do{
                pn_status_t st=pn_epub_page_prepare(&pool,&a.epub,argv[i],salt,pages?&pos:NULL,&l,&m,&page);
                if(st!=PN_OK)printf("status=%d path=%s page=%zu\n",st,argv[i],pages);
                assert(!st && page.count && ++pages<2000);
                for(size_t j=0;j<page.count;j++){
                    pn_epub_page_node_t *node=&page.nodes[j];
                    if(getenv("RV_COORD") && node->style.align==PN_XHTML_ALIGN_RIGHT)
                        printf("right page=%zu x=%d y=%d\n",pages,node->x_64/64,node->baseline);
                    assert(node->source_order>last);last=node->source_order;
                    if(node->x_64<0 || (node->x_64>=l.width*64 && node->metrics.advance_64>0))printf("bad page=%zu col=%u x=%d width=%d advance=%d cp=%x\n",pages,node->style.cell,node->x_64,l.width*64,node->metrics.advance_64,node->codepoint);
                    assert(node->x_64>=0 && (node->x_64<l.width*64 || (node->x_64==l.width*64 && !node->metrics.advance_64)));
                    if(!(node->style.cell&128))total++;
                }
                pos=page.next;
            }while(page.has_next);
            printf("%s width=%d pages=%zu nodes=%zu\n",argv[i],l.width,pages,total);
            pn_epub_page_release(&page);
        }
    }
    printf("cells=%u face=%u rare=%u missing=%u styled=%u peak=%zu\n",cells,faces,rare,misses,styles,pool.peak);
    if(getenv("RV_RARE"))assert(rare && styles);
    book_faces_close(&a);pn_font_chain_clear(&chain);pn_font_close(&a.primary);pn_font_system_close();
    pn_epub_close(&a.epub);assert(!pn_zip_close(&zip) && !pn_text_file_close(&file) && !pn_media_release(&media,&lease) && !pool.used && !pool.live);
}
