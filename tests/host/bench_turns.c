// SPDX-License-Identifier: Apache-2.0
// Host preparation only. No panel, no simulated sleep. Compare equal idle opportunities.
#define _POSIX_C_SOURCE 200809L
#include "pn_reader_app.h"
#include "pn_epub_app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static uint64_t micros(void){
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*1000000u+t.tv_nsec/1000u;
}
static uint8_t saved[342u*1216u];
static bool shown;
static uint64_t copy_us;
static pn_status_t present(void *ctx,const pn_frame_t *f,pn_refresh_t r){
    (void)ctx;(void)r;uint64_t t=micros();
    if(f->width!=684 || f->height!=1216)return PN_INVALID;
    for(int y=0;y<1216;y++)memcpy(saved+342*y,f->pixels+y*f->stride,342);
    copy_us=micros()-t;shown=true;
    return PN_OK;
}
int main(int argc,char **argv){
    if(argc!=5)return 2;
    unsigned steps=atoi(argv[3]),rounds=atoi(argv[4]);
    if(steps>2048 || rounds>1000)return 2;
    const char *ext=strrchr(argv[1],'.');
    bool epub=ext && !strcmp(ext,".epub");
    pn_pool_t pool;pn_pool_init(&pool,6u*1024u*1024u,NULL,NULL,NULL);
    pn_reader_app_t t={0};pn_epub_app_t e={0};
    pn_status_t s=epub?pn_epub_app_open(&e,&pool,argv[1],NULL,argv[2],44,0):
                       pn_reader_app_open(&t,&pool,argv[1],NULL,argv[2],44,0);
    puts("page,idle_us,foreground_us,total_hits,completed,checksum");
    for(unsigned i=0;i<=rounds && s==PN_OK;i++){
        uint64_t begin=micros();
        for(unsigned j=0;i && j<steps && micros()-begin<8000u;j++){
            pn_status_t v=epub?pn_epub_app_prefetch(&e):pn_reader_app_prefetch(&t);
            if(v!=PN_OK || (!epub && !pn_reader_app_warm_pending(&t)))break;
        }
        uint64_t start=micros();
        pn_reader_action_t action=i?PN_APP_NEXT:PN_APP_OPEN;
        shown=false;copy_us=0;
        s=epub?pn_epub_app_step(&e,action,i+1,present,NULL):pn_reader_app_step(&t,action,i+1,present,NULL);
        uint64_t end=micros();
        pn_page_bitmap_stats_t b=epub?pn_epub_app_prerender_stats(&e):pn_reader_app_prerender_stats(&t);
        if(s==PN_OK && !shown)return 1;
        uint32_t hash=2166136261u;
        for(size_t x=0;x<sizeof saved;x++)hash=(hash^saved[x])*16777619u;
        if(i && s==PN_OK)printf("%u,%llu,%llu,%zu,%zu,%08x\n",i,(unsigned long long)(start-begin),(unsigned long long)(end-start-copy_us),b.hits,b.completed,hash);
    }
    pn_status_t closed=epub?pn_epub_app_close(&e,rounds+2):pn_reader_app_close(&t,rounds+2);
    if(s!=PN_OK || closed!=PN_OK || pool.used || pool.live){
        fprintf(stderr,"turn=%d close=%d remaining=%zu\n",s,closed,pool.used);return 1;
    }
    return 0;
}
