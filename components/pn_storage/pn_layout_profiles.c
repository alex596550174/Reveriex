/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_layout_profiles.h"
#include <stdio.h>
#include <string.h>

static const char *const parts[]={"style","fonts","sbar"};
typedef struct {
    unsigned bank;
    uint8_t tag;
    char name[PN_LAYOUT_NAME];
} head_t;

static void stem(char out[80],const pn_book_id_t *book,int slot){
    if(slot>=0){snprintf(out,80,"layout-%d",slot+1);return;}
    if(!book){strcpy(out,"global-layout");return;}
    for(unsigned i=0;i<32;i++)snprintf(out+2*i,3,"%02x",book->sha256[i]);
    strcpy(out+64,".layout");
}
static pn_status_t files(pn_journal_files_t *f,pn_journal_io_t *io,pn_media_t *m,const pn_media_lease_t *l,const char *root,const char *key,const char *suffix){
    char a[PN_JOURNAL_PATH_MAX],b[PN_JOURNAL_PATH_MAX];
    int n=snprintf(a,sizeof a,"%s/%s%s.a",root,key,suffix);
    if(n<0 || (size_t)n>=sizeof a)return PN_LIMIT;
    memcpy(b,a,(size_t)n+1);b[n-1]='b';
    return pn_journal_files_init(f,m,l,a,b,io);
}
static pn_status_t read_head(const pn_journal_io_t *io,head_t *h){
    pn_record_t r;pn_status_t s=pn_journal_load(io,&r);
    if(s!=PN_OK)return s;
    if(r.size<7 || memcmp(r.payload,"PNLP",4))return PN_CORRUPT;
    uint8_t ver=r.payload[4];
    if(ver!=1 && ver!=2)return PN_UNSUPPORTED;
    if(r.payload[5]>1)return PN_CORRUPT;
    if(ver==1){
        if(r.size-6>PN_LAYOUT_NAME || r.payload[r.size-1] || memchr(r.payload+6,0,r.size-7))return PN_CORRUPT;
        h->bank=r.payload[5];h->tag=PN_LAYOUT_TAG_PORTRAIT;memcpy(h->name,r.payload+6,r.size-6);return PN_OK;
    }
    if(r.size<8 || r.payload[6]>=PN_LAYOUT_TAG_COUNT || r.size-7>PN_LAYOUT_NAME || r.payload[r.size-1] || memchr(r.payload+7,0,r.size-8))return PN_CORRUPT;
    h->bank=r.payload[5];h->tag=r.payload[6];memcpy(h->name,r.payload+7,r.size-7);return PN_OK;
}
static pn_status_t publish(const pn_journal_io_t *io,unsigned bank,uint8_t tag,const char *name){
    if(tag>=PN_LAYOUT_TAG_COUNT)tag=PN_LAYOUT_TAG_PORTRAIT;
    uint8_t bytes[7+PN_LAYOUT_NAME]={'P','N','L','P',tag?2u:1u,(uint8_t)bank};
    size_t head_len=tag?7u:6u;
    if(tag)bytes[6]=tag;
    size_t len=strlen(name)+1;memcpy(bytes+head_len,name,len);
    pn_status_t s=pn_journal_save(io,bytes,head_len+len);
    // 同步失败可能发生在提交之后；以重新读取的活动组为准。/ A sync error can follow a commit; resolve it against the authoritative head.
    head_t actual;
    if(s!=PN_OK && read_head(io,&actual)==PN_OK && actual.bank==bank && actual.tag==tag && !strcmp(actual.name,name))return PN_OK;
    return s;
}
static pn_status_t member(pn_journal_files_t *f,pn_journal_io_t *io,pn_media_t *m,const pn_media_lease_t *l,const char *root,const char *key,unsigned bank,pn_layout_part_t part){
    char suffix[24];snprintf(suffix,sizeof suffix,".%u.%s",bank,parts[part]);
    return files(f,io,m,l,root,key,suffix);
}
pn_status_t pn_layout_open_part(pn_layout_bank_t *bank,pn_journal_files_t *f,pn_media_t *m,const pn_media_lease_t *l,const char *root,const pn_book_id_t *book,pn_layout_part_t part,pn_journal_io_t *io){
    if(!bank || !root || !*root || (unsigned)part>PN_LAYOUT_BARS)return PN_INVALID;
    char key[80];stem(key,book,-1);
    if(*bank==PN_LAYOUT_UNRESOLVED){
        head_t h;
        pn_status_t s=files(f,io,m,l,root,key,"");
        if(s==PN_OK)s=read_head(io,&h);
        if(s==PN_EMPTY)*bank=PN_LAYOUT_LEGACY;
        else if(s==PN_OK)*bank=h.bank?PN_LAYOUT_BANK_B:PN_LAYOUT_BANK_A;
        else return s;
    }
    if(*bank==PN_LAYOUT_BANK_A || *bank==PN_LAYOUT_BANK_B)return member(f,io,m,l,root,key,*bank==PN_LAYOUT_BANK_B,part);
    if(*bank!=PN_LAYOUT_LEGACY)return PN_INVALID;
    if(book)snprintf(key+64,16,".%s",parts[part]);
    else strcpy(key,part==PN_LAYOUT_STYLE?"global_style":part==PN_LAYOUT_FONTS?"fonts":"status_bar");
    return files(f,io,m,l,root,key,"");
}
pn_status_t pn_layout_part_files(pn_journal_files_t *f,pn_media_t *m,const pn_media_lease_t *l,const char *root,const pn_book_id_t *book,pn_layout_part_t part,pn_journal_io_t *io){
    pn_layout_bank_t bank=PN_LAYOUT_UNRESOLVED;
    return pn_layout_open_part(&bank,f,m,l,root,book,part,io);
}
/* 一次操作持有一个介质租约，可复用文件适配器依次处理三部分。/ Hold one lease throughout and reuse the file adapter for all three members. */
typedef struct {
    pn_media_t *media;
    const char *root;
    pn_media_lease_t lease;
    char key[80];
    pn_journal_files_t files;
    pn_journal_io_t io;
    head_t head;
} group_t;

static pn_status_t bind_head(group_t *g){
    return files(&g->files,&g->io,g->media,&g->lease,g->root,g->key,"");
}
static pn_status_t bind_part(group_t *g,pn_layout_part_t part){
    return member(&g->files,&g->io,g->media,&g->lease,g->root,g->key,g->head.bank,part);
}
static pn_status_t finish(group_t *g,pn_status_t status){
    pn_status_t released=pn_media_release(g->media,&g->lease);
    return status==PN_OK?released:status;
}
static pn_status_t open_group(group_t *g,pn_media_t *media,const char *root,const pn_book_id_t *book,int slot,pn_media_access_t access,bool create){
    if(!media || !root || !*root)return PN_UNSUPPORTED;
    g->media=media;g->root=root;stem(g->key,book,slot);
    pn_status_t s=pn_media_acquire(media,access,&g->lease);
    if(s!=PN_OK)return s;
    s=bind_head(g);
    if(s==PN_OK)s=read_head(&g->io,&g->head);
    if(s==PN_EMPTY && create){g->head=(head_t){.bank=1};return PN_OK;}
    return s==PN_OK?PN_OK:finish(g,s);
}
static bool valid_name(const char *name){
    return name && *name && strlen(name)<PN_LAYOUT_NAME && strspn(name," ")!=strlen(name);
}
static pn_status_t commit_group(group_t *g,uint8_t tag,const char *name){
    pn_status_t s=bind_head(g);
    return s==PN_OK?publish(&g->io,g->head.bank,tag,name):s;
}
pn_status_t pn_layout_slot_info(pn_media_t *media,const char *root,unsigned slot,char name[PN_LAYOUT_NAME],uint8_t *tag){
    if(slot>=PN_LAYOUT_SLOTS || !name)return PN_INVALID;
    group_t g;pn_status_t s=open_group(&g,media,root,NULL,(int)slot,PN_MEDIA_READ,false);
    if(s!=PN_OK)return s;
    strcpy(name,g.head.name);
    if(tag)*tag=g.head.tag;
    return finish(&g,PN_OK);
}
pn_status_t pn_layout_name(pn_media_t *media,const char *root,unsigned slot,char name[PN_LAYOUT_NAME]){
    return pn_layout_slot_info(media,root,slot,name,NULL);
}
pn_layout_orient_tag_t pn_layout_current_tag(void){
    if(!pn_ui_landscape())return PN_LAYOUT_TAG_PORTRAIT;
    return pn_landscape_dual_active()?PN_LAYOUT_TAG_LAND_DUAL:PN_LAYOUT_TAG_LAND_SINGLE;
}
void pn_layout_clamp_for_orientation(pn_layout_profile_t *v,pn_orientation_t orient){
    if(!v)return;
    if(orient!=PN_ORIENT_PORTRAIT){
        if(v->style.margin_top>PN_LAND_MARGIN_MAX)v->style.margin_top=(uint16_t)(PN_LAND_MARGIN_MAX&~1u);
        if(v->style.margin_bottom>PN_LAND_MARGIN_MAX)v->style.margin_bottom=(uint16_t)(PN_LAND_MARGIN_MAX&~1u);
        if(v->bars.margin_px>PN_LAND_MARGIN_MAX)v->bars.margin_px=(uint16_t)(PN_LAND_MARGIN_MAX&~1u);
        if(v->bars.bottom_margin_px>PN_LAND_MARGIN_MAX)v->bars.bottom_margin_px=(uint16_t)(PN_LAND_MARGIN_MAX&~1u);
    }else{
        if(v->style.margin_top>PN_STYLE_VERTICAL_MARGIN_MAX)v->style.margin_top=(uint16_t)(PN_STYLE_VERTICAL_MARGIN_MAX&~1u);
        if(v->style.margin_bottom>PN_STYLE_VERTICAL_MARGIN_MAX)v->style.margin_bottom=(uint16_t)(PN_STYLE_VERTICAL_MARGIN_MAX&~1u);
    }
}
pn_status_t pn_layout_load(pn_media_t *media,const char *root,pn_pool_t *pool,unsigned slot,pn_layout_profile_t *out){
    if(slot>=PN_LAYOUT_SLOTS || !pool || !out)return PN_INVALID;
    group_t g;pn_status_t s=open_group(&g,media,root,NULL,(int)slot,PN_MEDIA_READ,false);
    if(s!=PN_OK)return s;
    pn_layout_profile_t *next=pn_alloc_tagged(pool,PN_MEM_UI,sizeof *next);
    if(!next)return finish(&g,PN_NO_MEMORY);
    memset(next,0,sizeof *next);
    next->orient_tag=g.head.tag;
    pn_book_id_t id=pn_style_global_id();
    s=bind_part(&g,PN_LAYOUT_STYLE);
    if(s==PN_OK)s=pn_style_load(&g.io,&id,&next->style);
    if(s==PN_OK)s=bind_part(&g,PN_LAYOUT_FONTS);
    if(s==PN_OK)s=pn_font_preferences_load(&g.io,pool,NULL,&next->fonts);
    if(s==PN_OK)s=bind_part(&g,PN_LAYOUT_BARS);
    if(s==PN_OK)s=pn_status_bar_prefs_load(&g.io,&next->bars);
    s=finish(&g,s==PN_EMPTY?PN_CORRUPT:s);
    if(s==PN_OK)*out=*next;
    pn_free(next);
    return s;
}
static pn_status_t save_group(pn_media_t *media,const char *root,pn_pool_t *pool,const pn_book_id_t *book,int slot,const char *name,const pn_layout_profile_t *v){
    if(!pool || !v || pn_style_validate(&v->style)!=PN_OK || pn_font_preferences_validate(&v->fonts,true)!=PN_OK || pn_status_bar_prefs_validate(&v->bars)!=PN_OK)return PN_INVALID;
    group_t g;pn_status_t s=open_group(&g,media,root,book,slot,PN_MEDIA_WRITE,true);
    if(s!=PN_OK)return s;
    g.head.bank^=1u;
    pn_book_id_t id=book?*book:pn_style_global_id();
    s=bind_part(&g,PN_LAYOUT_STYLE);
    if(s==PN_OK)s=pn_style_save(&g.io,&id,&v->style);
    if(s==PN_OK)s=bind_part(&g,PN_LAYOUT_FONTS);
    if(s==PN_OK)s=pn_font_preferences_save(&g.io,pool,book,&v->fonts);
    if(s==PN_OK)s=bind_part(&g,PN_LAYOUT_BARS);
    if(s==PN_OK)s=pn_status_bar_prefs_save(&g.io,&v->bars);
    uint8_t tag=(slot>=0 && v->orient_tag<PN_LAYOUT_TAG_COUNT)?v->orient_tag:PN_LAYOUT_TAG_PORTRAIT;
    if(s==PN_OK)s=commit_group(&g,tag,name);
    return finish(&g,s);
}
pn_status_t pn_layout_save(pn_media_t *media,const char *root,pn_pool_t *pool,unsigned slot,const char *name,const pn_layout_profile_t *v){
    if(slot>=PN_LAYOUT_SLOTS || !valid_name(name))return PN_INVALID;
    return save_group(media,root,pool,NULL,(int)slot,name,v);
}
pn_status_t pn_layout_rename(pn_media_t *media,const char *root,unsigned slot,const char *name){
    if(slot>=PN_LAYOUT_SLOTS || !valid_name(name))return PN_INVALID;
    group_t g;pn_status_t s=open_group(&g,media,root,NULL,(int)slot,PN_MEDIA_WRITE,false);
    if(s!=PN_OK)return s;
    return finish(&g,publish(&g.io,g.head.bank,g.head.tag,name));
}
pn_status_t pn_layout_install(pn_media_t *media,const char *root,pn_pool_t *pool,const pn_book_id_t *book,const pn_layout_profile_t *v){
    return save_group(media,root,pool,book,-1,"",v);
}
pn_status_t pn_layout_follow_global(pn_media_t *media,const char *root,const pn_book_id_t *book){
    if(!book)return PN_INVALID;
    group_t g;pn_status_t s=open_group(&g,media,root,book,-1,PN_MEDIA_WRITE,false);
    if(s!=PN_OK)return s;
    g.head.bank^=1u;
    // 三个空记录分别表示继承；全部就绪才切换，不会重新启用旧版独立设置。/ An empty bank inherits all three settings without exposing legacy overrides.
    for(unsigned i=0;i<=PN_LAYOUT_BARS && s==PN_OK;i++){
        s=bind_part(&g,(pn_layout_part_t)i);
        if(s==PN_OK)s=pn_style_clear_files(&g.files);
    }
    if(s==PN_OK)s=commit_group(&g,PN_LAYOUT_TAG_PORTRAIT,"");
    return finish(&g,s);
}
