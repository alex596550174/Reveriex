// SPDX-License-Identifier: Apache-2.0
// 按图生成虚拟章节，图像仍走原始 ZIP 校验。/ Virtual chapters retain ZIP verification for images.
#include <stdlib.h>
#include <stdio.h>
#include <strings.h>
bool pn_cbz_path(const char *path){
    const char *dot=path?strrchr(path,'.'):NULL;
    return dot && !strcasecmp(dot,".cbz");
}
static bool comic_digit(char c){return c>='0' && c<='9';}
static int comic_order(const void *left,const void *right){
    const char *x=(*(item_t *const *)left)->path,*y=(*(item_t *const *)right)->path;
    const char *a=x,*b=y;
    while(*a && *b){
        if(comic_digit(*a) && comic_digit(*b)){
            while(*a=='0')a++;
            while(*b=='0')b++;
            const char *p=a,*q=b;
            while(comic_digit(*a))a++;
            while(comic_digit(*b))b++;
            if(a-p!=b-q)return a-p<b-q?-1:1;
            int d=memcmp(p,q,(size_t)(a-p));
            if(d)return d;
        }else{
            if(*a!=*b)return (unsigned char)*a-(unsigned char)*b;
            a++;b++;
        }
    }
    return *a || *b?(*a?1:-1):strcmp(x,y);
}
static pn_status_t comic_index(epub_t *b){
    size_t count=pn_zip_count(b->zip);
    if(!count || count>PN_EPUB_ITEMS_MAX)return PN_LIMIT;
    b->items=pn_alloc_tagged(b->pool,PN_MEM_DOCUMENT,count*sizeof *b->items);
    if(!b->items)return PN_NO_MEMORY;
    for(size_t i=0;i<count;i++){
        pn_zip_info_t z;
        pn_status_t s=pn_zip_info(b->zip,(uint32_t)i,&z);
        if(s!=PN_OK)return s;
        const char *dot=strrchr(z.path,'.');
        if(z.directory || !dot || z.path[0]=='.' || strstr(z.path,"/.") || !strncmp(z.path,"__MACOSX/",9))continue;
        if(strcasecmp(dot,".jpg") && strcasecmp(dot,".jpeg") && strcasecmp(dot,".png") && strcasecmp(dot,".webp"))continue;
        if(!z.unpacked)return PN_CORRUPT;
        item_t *it=pn_alloc_tagged(b->pool,PN_MEM_DOCUMENT,sizeof *it+24+strlen(z.path)+1);
        if(!it)return PN_NO_MEMORY;
        *it=(item_t){.id=(char *)(it+1),.path=(char *)(it+1)+24,.index=(uint32_t)i,.media=PN_EPUB_XHTML,.unpacked=1};
        snprintf(it->id,24,"page%u",(unsigned)i);
        strcpy(it->path,z.path);
        b->items[b->info.manifest_count++]=it;
    }
    count=b->info.manifest_count;
    if(!count)return PN_UNSUPPORTED;
    qsort(b->items,count,sizeof *b->items,comic_order);
    b->spine=pn_alloc_tagged(b->pool,PN_MEM_DOCUMENT,count*sizeof *b->spine);
    if(!b->spine)return PN_NO_MEMORY;
    for(size_t i=0;i<count;i++)b->spine[i]=(spine_t){.item=b->items[i],.linear=true};
    b->info.spine_count=count;
    b->info.cbz=b->info.cover_declared=true;
    strcpy(b->info.cover_path,b->items[0]->path);
    return index_spine(b);
}
pn_status_t pn_cbz_open(pn_epub_t *epub,pn_pool_t *pool,pn_zip_t *zip){
    if(!epub || epub->impl || !pool || !zip || !zip->impl)return PN_INVALID;
    epub_t *b=pn_alloc_tagged(pool,PN_MEM_DOCUMENT,sizeof *b);
    if(!b)return PN_NO_MEMORY;
    *b=(epub_t){.pool=pool,.zip=zip};
    epub->impl=b;
    pn_status_t s=comic_index(b);
    if(s!=PN_OK)pn_epub_close(epub);
    return s;
}
static pn_status_t comic_chapter(epub_t *b,const char *path,pn_epub_chapter_input_t *input){
    const char *base=strrchr(path,'/');
    base=base?base+1:path;
    char *buf=pn_alloc_tagged(b->pool,PN_MEM_DOCUMENT,160+3*strlen(base));
    if(!buf)return PN_NO_MEMORY;
    strcpy(buf,"<html xmlns=\"http://www.w3.org/1999/xhtml\"><body><img src=\"");
    char *p=buf+strlen(buf);
    for(;*base;base++){
        if(strchr("%?#&\"<>: ",*base)){
            snprintf(p,4,"%%%02X",(unsigned)(unsigned char)*base);
            p+=3;
        }else *p++=*base;
    }
    strcpy(p,"\"/></body></html>");
    input->bytes=input->generated=(uint8_t *)buf;
    input->size=strlen(buf);
    return PN_OK;
}
