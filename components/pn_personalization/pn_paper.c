/* SPDX-License-Identifier: Apache-2.0
 * 中文：选中图片只加载一次，缓存压缩落卡，翻页无文件操作。 / English: load selected artwork once, compress persistent caches, and perform no file IO on turns. */
#include "pn_paper.h"
#include "pn_builtin_art.h"
#include "pn_catalog.h"
#include "pn_orientation.h"
#include "pn_scan_dirs.h"
#include "pn_sd_layout.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
const char *pn_paper_directory(void){
#ifndef ESP_PLATFORM
    const char *path=getenv("PN_BACKGROUND_DIR");if(path && *path)return path;
#endif
    return PN_SD_MOUNT "/" PN_SD_BACKGROUNDS;
}
const char *pn_paper_cache_directory(void){
#ifndef ESP_PLATFORM
    const char *path=getenv("PN_BACKGROUND_CACHE");if(path && *path)return path;
#endif
    return PN_SD_MOUNT "/" PN_SD_BACKGROUND_CACHE;
}
bool pn_paper_matches(const pn_paper_t *p,const pn_style_t *s){return p && s && (s->background==PN_READING_BACKGROUND_EXTERNAL?(!strcmp(p->name,s->background_name) && !memcmp(p->identity.sha256,s->background_identity.sha256,32) && (!p->frame.pixels || (p->frame.width==pn_ui_width() && p->frame.height==pn_ui_height()))):!p->name[0]);}
void pn_paper_fallback(pn_paper_t *p,const pn_style_t *s){if(p && !p->frame.pixels && s && s->background==PN_READING_BACKGROUND_EXTERNAL){memcpy(p->name,s->background_name,sizeof p->name);p->identity=s->background_identity;}}
void pn_paper_close(pn_paper_t *p){if(p){pn_free(p->frame.pixels);memset(p,0,sizeof *p);}}

typedef struct {
    pn_pool_t *pool;
    pn_media_t *media;
    const pn_media_lease_t *lease;
    const pn_style_t *style;
    const char *first;
    char *match;
    pn_status_t status;
} paper_lookup_t;

static void find_same_name(void *ctx,const char *path){
    paper_lookup_t *lookup=ctx;
    if(lookup->status!=PN_STALE_JOB || !strcmp(path,lookup->first) ||
        strcmp(strrchr(path,'/')+1,lookup->style->background_name))return;
    pn_book_id_t id;
    pn_status_t status=pn_identity_file_pooled(lookup->pool,lookup->media,lookup->lease,path,8u*1024u*1024u,&id);
    if(status==PN_LIMIT)return;
    if(status!=PN_OK){lookup->status=status;return;}
    if(memcmp(id.sha256,lookup->style->background_identity.sha256,sizeof id.sha256))return;
    strcpy(lookup->match,path);
    lookup->status=PN_OK;
}

pn_status_t pn_paper_open(pn_paper_t *p,pn_pool_t *pool,pn_media_t *media,const pn_media_lease_t *lease,const pn_style_t *s){
    if(!p || p->frame.pixels || !pool || !media || !lease || pn_style_validate(s)!=PN_OK)return PN_INVALID;
    if(s->background!=PN_READING_BACKGROUND_EXTERNAL)return PN_OK;
    char path[PN_JOURNAL_PATH_MAX];
    if(!pn_scan_dirs_find_file(PN_SCAN_CAT_BACKGROUNDS,pn_paper_directory(),s->background_name,path,sizeof path)){
        int n=snprintf(path,sizeof path,"%s/%s",pn_paper_directory(),s->background_name);if(n<1 || (size_t)n>=sizeof path)return PN_LIMIT;
    }
    uint8_t *pixels=pn_alloc_tagged(pool,PN_MEM_FRAME,PN_WALLPAPER_BYTES);if(!pixels)return PN_NO_MEMORY;
    pn_frame_t f;(void)pn_frame_bind(&f,pixels,PN_WALLPAPER_BYTES,pn_ui_width(),pn_ui_height());
    size_t free=pool->limit>pool->used?pool->limit-pool->used:0,budget=free>256u*1024u?free-256u*1024u:1;
    if(budget>2u*1024u*1024u)budget=2u*1024u*1024u;
    pn_wallpaper_transform_t transform={.fit=PN_WALLPAPER_COVER};
    const char *cache=pn_paper_cache_directory();
    pn_status_t status=pn_wallpaper_prepare_identified(pool,media,lease,path,transform,budget,&f,cache,&s->background_identity,NULL);
    if(status==PN_STALE_JOB){
        // 旧记录已有文件名和摘要，同名时按图库实际来源匹配；目录句柄关闭后再解码。/ Existing records carry name and digest; resolve aliases in the gallery and decode after closing the directories.
        char match[PN_CATALOG_PATH_MAX];
        paper_lookup_t lookup={.pool=pool,.media=media,.lease=lease,.style=s,.first=path,
            .match=match,.status=PN_STALE_JOB};
        status=pn_catalog_visit_images(media,lease,pn_paper_directory(),find_same_name,&lookup);
        if(status==PN_OK)status=lookup.status;
        if(status==PN_OK)status=pn_wallpaper_prepare_identified(pool,media,lease,match,transform,budget,&f,cache,&s->background_identity,NULL);
    }
    if(status!=PN_OK){pn_free(pixels);return status;}
    p->frame=f;p->identity=s->background_identity;memcpy(p->name,s->background_name,sizeof p->name);return PN_OK;
}
static bool paper_frame_valid(const pn_frame_t *f){
    return f && f->pixels && ((f->width==684 && f->height==1216 && f->stride>=342) || (f->width==1216 && f->height==684 && f->stride>=608));
}
pn_status_t pn_paper_region(const pn_paper_t *p,unsigned id,pn_frame_t *f,int y,int height){
    if(id!=PN_READING_BACKGROUND_EXTERNAL)return pn_reading_background_region(id,f,y,height);
    if(!paper_frame_valid(f) || y<0 || height<1 || y>f->height-height)return PN_INVALID;
    if(!p || !p->frame.pixels || p->frame.width!=f->width || p->frame.height!=f->height){pn_frame_rect(f,0,y,f->width,height,15);return PN_OK;}
    size_t row_bytes=(size_t)f->width/2u;
    for(int row=y;row<y+height;row++)memcpy(f->pixels+(size_t)row*f->stride,p->frame.pixels+(size_t)row*p->frame.stride,row_bytes);
    return PN_OK;
}
pn_status_t pn_paper_draw(const pn_paper_t *p,unsigned id,pn_frame_t *f){
    if(!f)return PN_INVALID;
    return id==PN_READING_BACKGROUND_EXTERNAL?pn_paper_region(p,id,f,0,f->height):pn_reading_background_draw(id,f);
}
pn_status_t pn_paper_region_style(const pn_paper_t *p,const pn_style_t *s,pn_frame_t *f,int y,int height){
    if(!s || !f)return PN_INVALID;
    if(!pn_style_has_bg_margins(s))return pn_paper_region(p,s->background,f,y,height);
    if(s->background!=PN_READING_BACKGROUND_EXTERNAL)return pn_reading_background_region_margins(s->background,f,y,height,s->bg_margin_top,s->bg_margin_bottom,s->bg_margin_left,s->bg_margin_right);
    return pn_paper_clip_style(p,s,f,0,y,f->width,height);
}
pn_status_t pn_paper_clip_style(const pn_paper_t *p,const pn_style_t *s,pn_frame_t *f,int x,int y,int w,int h){
    if(!s || !paper_frame_valid(f) || x<0 || y<0 || w<1 || h<1 || w>f->width-x || h>f->height-y)return PN_INVALID;
    if(s->background!=PN_READING_BACKGROUND_EXTERNAL)
        return pn_reading_background_clip(s->background,f,x,y,w,h,s->bg_margin_top,s->bg_margin_bottom,s->bg_margin_left,s->bg_margin_right);
    pn_frame_rect(f,x,y,w,h,15);
    if(!p || !p->frame.pixels || p->frame.width!=f->width || p->frame.height!=f->height)return PN_OK;
    int fw=f->width,fh=f->height;
    int bx=s->bg_margin_left,by=s->bg_margin_top,br=s->bg_margin_right,bb=s->bg_margin_bottom;
    if(fh==684 && (by+bb>=fh || by<-fh || bb<-fh || by>fh || bb>fh)){
        by=by*fh/1216;bb=bb*fh/1216;
        if(by+bb>=fh-32){int excess=by+bb-(fh-32);by-=excess/2;bb-=excess-excess/2;}
    }
    int bw=fw-bx-br,bh=fh-by-bb;
    if(bw<1 || bh<1)return PN_INVALID;
    int x0=x>bx?x:bx,x1=x+w<bx+bw?x+w:bx+bw;
    int y0=y>by?y:by,y1=y+h<by+bh?y+h:by+bh;
    for(int dy=y0;dy<y1;dy++){
        int sy=(dy-by)*fh/bh;
        for(int dx=x0;dx<x1;dx++)pn_frame_pixel(f,dx,dy,pn_frame_get(&p->frame,(dx-bx)*fw/bw,sy));
    }
    return PN_OK;
}
pn_status_t pn_paper_draw_style(const pn_paper_t *p,const pn_style_t *s,pn_frame_t *f){
    if(!s || !f)return PN_INVALID;
    if(!pn_style_has_bg_margins(s))return pn_paper_draw(p,s->background,f);
    return pn_paper_region_style(p,s,f,0,f->height);
}
