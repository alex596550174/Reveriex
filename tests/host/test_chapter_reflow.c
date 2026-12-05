/* SPDX-License-Identifier: Apache-2.0
 * 同源阅读入口的章分页回归 / Chapter pagination through both production readers. */
#include "pn_reader_app.h"
#include "test_remove_indexes.h"
#include "pn_epub_app.h"
#include "pn_reader_chrome.h"
#include "../../components/pn_reader/pn_chapter_pages.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static pn_epub_app_t epub;
static pn_reader_app_t txt;
static uint64_t now=1;
static pn_reader_bar_info_t bar;
static char title[128];
static uint32_t body_hash;
static uint64_t txt_second;
static bool separate_spines;

static bool reject_frame;

pn_status_t __real_pn_reader_custom_bar_render(pn_font_t *,pn_font_t *,pn_frame_t *,const pn_reader_bar_info_t *,unsigned);
pn_status_t __wrap_pn_reader_custom_bar_render(pn_font_t *ui,pn_font_t *fallback,pn_frame_t *frame,const pn_reader_bar_info_t *info,unsigned background){
    bar=*info;snprintf(title,sizeof title,"%s",info->chapter?info->chapter:"");
    return __real_pn_reader_custom_bar_render(ui,fallback,frame,info,background);
}
static pn_status_t present(void *ctx,const pn_frame_t *f,pn_refresh_t profile){
    (void)ctx;(void)profile;
    if(reject_frame)return PN_IO;
    body_hash=2166136261u;
    for(int y=100;y<1100;y++)for(size_t x=0;x<(size_t)f->stride;x++)
        body_hash=(body_hash^f->pixels[y*f->stride+x])*16777619u;
    return PN_OK;
}
static pn_status_t step(pn_reader_action_t action){
    int book=bar.book_basis,chapter=bar.chapter_basis;
    bool second=!strcmp(title,"第二章 远山");
    pn_status_t s=epub.impl?pn_epub_app_step(&epub,action,now++,present,NULL):pn_reader_app_step(&txt,action,now++,present,NULL);
    if(s==PN_OK && action==PN_APP_NEXT && txt.impl && txt_second){
        // 下一页的实际首字节也是上一页的结束位置。用原书范围独立核对两个百分比。
        // The next displayed start is the previous end. Check both percentages against raw source offsets.
        pn_txt_progress_t at;assert(pn_reader_app_progress(&txt,&at)==PN_OK);
        uint64_t first=second?txt_second:0,limit=second?at.source_size:txt_second;
        uint64_t end=at.source_offset<limit?at.source_offset:limit;
        assert(book==(int)(at.source_offset*10000/at.source_size));
        assert(chapter==(int)((end-first)*10000/(limit-first)));
    }
    return s;
}
static void settle(void){
    for(unsigned i=0;i<100;i++){
        pn_status_t s=epub.impl?pn_epub_app_chapter_tick(&epub,present,NULL):pn_reader_app_chapter_tick(&txt,present,NULL);
        if(s==PN_EMPTY)break;
        assert(s==PN_BUSY || s==PN_OK);
    }
    unsigned basis;size_t section,count;
    assert((epub.impl?pn_epub_app_percent(&epub,&basis,&section,&count):pn_reader_app_percent(&txt,&basis))==PN_OK);
    pn_recent_item_t recent;
    assert((epub.impl?pn_epub_app_recent_item(&epub,&recent):pn_reader_app_recent_item(&txt,&recent))==PN_OK);
    assert(recent.progress==basis);
    unsigned lock_basis;size_t lock_section,lock_count;
    assert((epub.impl?pn_epub_app_recent_percent(&epub,&lock_basis,&lock_section,&lock_count):pn_reader_app_recent_percent(&txt,&lock_basis))==PN_OK);
    assert(lock_basis==basis && (!epub.impl || (lock_section==section && lock_count==count)));
    assert((int)basis==bar.book_basis && bar.chapter_page && bar.chapter_page<=bar.chapter_pages);
    assert(bar.book_basis<=10000 && bar.chapter_basis>=0 && bar.chapter_basis<=10000);
    if(separate_spines){
        // 两个 XHTML 等长，各占全书一半，允许一字节和一个万分点的向下取整。
        // Equal-size XHTML resources each weigh half the book, allowing byte and basis-point flooring.
        int expected=(!strcmp(title,"第二章 远山")?5000:0)+bar.chapter_basis/2;
        assert(bar.book_basis<=expected+1 && bar.book_basis>=expected-4);
    }
}
static void to_end(void){
    for(unsigned i=0;i<40;i++){
        unsigned page=bar.chapter_page,total=bar.chapter_pages;
        int percent=bar.book_basis,chapter=bar.chapter_basis;
        pn_status_t s=step(PN_APP_NEXT);
        if(s==PN_EMPTY){assert(page==total && chapter==10000 && percent==10000);return;}
        assert(s==PN_OK);settle();
        assert(bar.chapter_page==page+1 && bar.chapter_pages==total);
        assert(bar.book_basis>percent && bar.chapter_basis>chapter);
    }
    assert(0);
}
int main(int argc,char **argv){
    assert(argc==2 || argc==3);
    assert(reading_fraction(UINT64_MAX-1,UINT64_MAX,10000)==9999);
    assert(reading_fraction(UINT64_MAX/2,UINT64_MAX,UINT64_MAX)==UINT64_MAX/2);
    pn_pool_t pool;assert(pn_pool_init(&pool,6u*1024u*1024u,NULL,NULL,NULL)==0);
    bool is_epub=strstr(argv[1],".epub")!=NULL;
    separate_spines=strstr(argv[1],"/split.epub")!=NULL;
    if(!is_epub && argc==2){
        FILE *book=fopen(argv[1],"rb");assert(book);
        char line[256];
        while(fgets(line,sizeof line,book)){
            if(!strncmp(line,"第二章",strlen("第二章"))){txt_second=(uint64_t)ftell(book)-strlen(line);break;}
        }
        assert(txt_second && fclose(book)==0);
    }
    char state[512];snprintf(state,sizeof state,"%s-state",argv[1]);
    assert((is_epub?pn_epub_app_open(&epub,&pool,argv[1],NULL,state,44,0):pn_reader_app_open(&txt,&pool,argv[1],NULL,state,44,0))==PN_OK);
    pn_status_bar_prefs_t prefs=pn_status_bar_prefs_default();
    prefs.enabled=true;prefs.slots[1]=PN_SBAR_SLOT_CHAPTER_PERCENT;prefs.bottom_slots[2]=PN_SBAR_SLOT_CHAPTER_PAGES;
    pn_status_bar_set_active(&prefs);
    assert(step(PN_APP_OPEN)==PN_OK);settle();
    if(argc==3){
        assert(bar.chapter_page==1 && bar.chapter_pages==1 && bar.chapter_basis==10000 && bar.book_basis==10000);
        assert(step(PN_APP_PREVIOUS)==PN_EMPTY && step(PN_APP_NEXT)==PN_EMPTY);
        assert((is_epub?pn_epub_app_close(&epub,now):pn_reader_app_close(&txt,now))==PN_OK && !pool.live);
        return 0;
    }
    for(unsigned i=0;strcmp(title,"第二章 远山");i++){
        assert(i<40);unsigned p=bar.chapter_page,n=bar.chapter_pages;int chapter=bar.chapter_basis;
        assert(step(PN_APP_NEXT)==PN_OK);settle();
        if(!strcmp(title,"第二章 远山"))assert(p==n && chapter==10000 && bar.chapter_page==1);
        else assert(bar.chapter_page==p+1);
    }
    unsigned old=bar.chapter_pages;
    pn_style_t style;
    assert((is_epub?pn_epub_app_style_get(&epub,&style):pn_reader_app_style_get(&txt,&style))==PN_OK);
    style.pixels=56;
    assert((is_epub?pn_epub_app_style_apply(&epub,&style,now++,present,NULL):pn_reader_app_style_apply(&txt,&style,now++,present,NULL))==PN_OK);
    settle();unsigned p=bar.chapter_page,n=bar.chapter_pages;int percent=bar.book_basis;uint32_t body=body_hash;
    assert(p==1 && n>old);
    assert(step(PN_APP_PREVIOUS)==PN_OK);settle();
    assert(!strcmp(title,"第一章 春雨") && bar.chapter_page==bar.chapter_pages && bar.chapter_basis==10000 && bar.book_basis<percent);
    assert(step(PN_APP_NEXT)==PN_OK);settle();
    assert(!strcmp(title,"第二章 远山") && bar.chapter_page==p && bar.chapter_pages==n && bar.book_basis==percent && body_hash==body);
    to_end();
    if(is_epub){
        assert(pn_epub_app_toc_jump(&epub,1,now++,present,NULL)==PN_OK);settle();
        assert(bar.chapter_page==1 && bar.chapter_pages==n);to_end();
    }
    // 在章中间缩小字号，再连续回翻两页，核对实际正文往返及页码递增。
    // Shrink mid-chapter and reverse twice, checking page ordinals and body round trips.
    assert(step(PN_APP_PREVIOUS)==PN_OK);settle();
    style.pixels=48;
    assert((is_epub?pn_epub_app_style_apply(&epub,&style,now++,present,NULL):pn_reader_app_style_apply(&txt,&style,now++,present,NULL))==PN_OK);
    settle();p=bar.chapter_page;n=bar.chapter_pages;percent=bar.book_basis;body=body_hash;
    assert(p>=3);
    for(unsigned i=1;i<=2;i++){
        assert(step(PN_APP_PREVIOUS)==PN_OK);settle();
        assert(bar.chapter_page==p-i && bar.chapter_pages==n);
    }
    for(unsigned i=1;i<=2;i++){assert(step(PN_APP_NEXT)==PN_OK);settle();assert(bar.chapter_page==p-2+i);}
    assert(bar.book_basis==percent && body_hash==body);
    reject_frame=true;
    assert(step(PN_APP_NEXT)==PN_IO);reject_frame=false;
    size_t section,count;unsigned actual;
    assert((is_epub?pn_epub_app_percent(&epub,&actual,&section,&count):pn_reader_app_percent(&txt,&actual))==PN_OK && actual==(unsigned)percent);
    pn_recent_item_t saved;
    assert((is_epub?pn_epub_app_recent_item(&epub,&saved):pn_reader_app_recent_item(&txt,&saved))==PN_OK && saved.progress==actual);
    assert(step(PN_APP_OPEN)==PN_OK);settle();
    assert(bar.chapter_page==p && body_hash==body);
    assert((is_epub?pn_epub_app_close(&epub,now++):pn_reader_app_close(&txt,now++))==PN_OK && !pool.live);
    pn_test_remove_indexes(state);
    assert((is_epub?pn_epub_app_open(&epub,&pool,argv[1],NULL,state,44,now++):pn_reader_app_open(&txt,&pool,argv[1],NULL,state,44,now++))==PN_OK);
    assert(step(PN_APP_OPEN)==PN_OK);settle();
    assert(bar.chapter_page==p && bar.chapter_pages==n && body_hash==body && bar.book_basis==percent);
    assert(step(PN_APP_PREVIOUS)==PN_OK);settle();assert(bar.chapter_page+1==p && bar.chapter_pages==n);
    assert(step(PN_APP_NEXT)==PN_OK);settle();assert(body_hash==body);
    to_end();
    assert((is_epub?pn_epub_app_style_get(&epub,&style):pn_reader_app_style_get(&txt,&style))==PN_OK);
    style.vertical=true;
    assert((is_epub?pn_epub_app_style_apply(&epub,&style,now++,present,NULL):pn_reader_app_style_apply(&txt,&style,now++,present,NULL))==PN_OK);
    assert((is_epub?pn_epub_app_step(&epub,PN_APP_PREVIOUS,now++,present,NULL):pn_reader_app_step(&txt,PN_APP_PREVIOUS,now++,present,NULL))==PN_OK);
    unsigned vertical_progress;
    // 竖列内拖选同一段文字，正向和反向必须落在同一原文区间。/ Both drag directions must select the same source span.
    bool selected=false;
    for(int x=625;x>=490 && !selected;x-=12){
        pn_highlight_t down,up;
        pn_status_t hit=is_epub?pn_epub_app_select_text(&epub,x,300,x,540,&down,NULL):pn_reader_app_select_text(&txt,x,300,x,540,&down,NULL);
        if(hit!=PN_OK || !down.text[0] || down.start>=down.end)continue;
        assert((is_epub?pn_epub_app_select_text(&epub,x,540,x,300,&up,NULL):pn_reader_app_select_text(&txt,x,540,x,300,&up,NULL))==PN_OK);
        assert(up.start==down.start && up.end==down.end && !strcmp(up.text,down.text));
        selected=true;
    }
    assert(selected);
    assert((is_epub?pn_epub_app_percent(&epub,&vertical_progress,&section,&count):pn_reader_app_percent(&txt,&vertical_progress))==PN_OK);
    assert((is_epub?pn_epub_app_step(&epub,PN_APP_NEXT,now++,present,NULL):pn_reader_app_step(&txt,PN_APP_NEXT,now++,present,NULL))==PN_OK);
    assert((is_epub?pn_epub_app_percent(&epub,&actual,&section,&count):pn_reader_app_percent(&txt,&actual))==PN_OK && actual>vertical_progress);
    assert((is_epub?pn_epub_app_close(&epub,now):pn_reader_app_close(&txt,now))==PN_OK && !pool.live);
    return 0;
}
