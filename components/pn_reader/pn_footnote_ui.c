/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：同源 EPUB 脚注弹窗实现，见 pn_footnote_ui.h。
 * English: Shared EPUB footnote popup UI implementation, see pn_footnote_ui.h.
 */
#include "pn_footnote_ui.h"
#include "pn_widgets.h"
#include "pn_resource.h"
#include <stdio.h>
#include <string.h>

#define CARD_PAD_X 24
#define BODY_FONT_PX 25
#define BODY_LINE_PITCH 38
#define BODY_MAX_LINES 9u
typedef struct {
    int x,y,w,h;
    const pn_note_run_t *run;
} note_hit_t;

typedef struct fn_ui_impl {
    pn_epub_footnote_t meta;
    pn_note_content_t content;
    pn_pool_t *pool;
    pn_epub_app_t *app;
    struct fn_ui_impl *parent;
    char *text;
    size_t skip,text_len,seek;
    int sheet_y,height,width,left;
    bool fullscreen,ready;
    int frame_width,frame_height;
    size_t *starts,capacity,page_count,page_index;
    unsigned lines,hit_count;
    note_hit_t hits[48];
    const pn_note_run_t *zoom;
} fn_ui_impl_t;

static size_t utf8_len_one(const char *s){
    unsigned char c=(unsigned char)*s;
    if(!c)return 0;
    if(c<0x80u)return 1;
    if((c&0xE0u)==0xC0u)return s[1]?2:1;
    if((c&0xF0u)==0xE0u)return (s[1] && s[2])?3:1;
    if((c&0xF8u)==0xF0u)return (s[1] && s[2] && s[3])?4:1;
    return 1;
}

static pn_status_t sized_text(pn_font_t *font,pn_frame_t *frame,const char *value,int size,int x,int baseline,int width,pn_align_t align,uint8_t ink,bool bold){
    int original=font->pixels;
    pn_status_t s=pn_font_size(font,size);
    if(s==PN_OK)s=pn_w_text_ex(font,frame,value,x,baseline,width,align,ink,bold);
    pn_status_t restored=pn_font_size(font,original);
    return s==PN_OK?restored:s;
}

static void add_hit(fn_ui_impl_t *d,int x,int y,int w,int h,const pn_note_run_t *run){
    if(d->hit_count<sizeof d->hits/sizeof d->hits[0])
        d->hits[d->hit_count++]=(note_hit_t){x,y,w,h,run};
}

static pn_status_t draw_image(fn_ui_impl_t *d,pn_frame_t *frame,const char *src,int x,int y,int w,int h){
    char path[PN_ZIP_PATH_MAX],frag[PN_RESOURCE_FRAGMENT_MAX];
    pn_status_t s=pn_resource_resolve(d->meta.path,src,path,frag);
    if(s!=PN_OK)return s;
    return pn_epub_note_image(d->app,path,frame,x,y,w,h);
}

// Measure and paint with identical run boundaries. Only the visible page decodes images.
static pn_status_t layout(fn_ui_impl_t *d,pn_font_t *font,pn_frame_t *frame,size_t *next){
    size_t pos=d->starts[d->page_index],ri=0;
    const char *text=d->text;
    const int width=d->width-2*CARD_PAD_X,left=d->left+CARD_PAD_X;
    unsigned limit=d->fullscreen?(unsigned)(d->height-160)/BODY_LINE_PITCH:BODY_MAX_LINES;
    unsigned row=0;
    int col=0;
    if(frame)d->hit_count=0;
    while(pos<d->text_len && row<limit){
        if(text[pos]=='\n'){row++;col=0;pos++;continue;}
        while(ri<d->content.count && d->content.runs[ri].offset<=pos+d->skip)ri++;
        const pn_note_run_t *run=ri?&d->content.runs[ri-1]:NULL;
        unsigned flags=run?run->flags:0;
        size_t end=ri<d->content.count?d->content.runs[ri].offset-d->skip:d->text_len;
        if(end>d->text_len)end=d->text_len;
        int y=d->sheet_y+104+(int)row*BODY_LINE_PITCH;
        int size=flags&(PN_NOTE_SUP|PN_NOTE_SUB)?18:BODY_FONT_PX;
        pn_status_t st=pn_font_size(font,size);
        if(st!=PN_OK)return st;
        if((flags&PN_NOTE_IMAGE) && run->target){
            if(row+5>limit)break;
            int h=5*BODY_LINE_PITCH-6;
            while(pos<end && text[pos]!='\n')pos++;
            if(frame){
                st=draw_image(d,frame,run->target,left,y-23,width,h);
                if(st==PN_OK)add_hit(d,left,y-23,width,h,run);
                else{
                    pn_frame_rect(frame,left,y-23,width,h,PN_UI_PAPER);
                    char alt[128];size_t n=0,start=run->offset>d->skip?run->offset-d->skip:0;
                    while(start+n<pos && n+4<sizeof alt)n+=utf8_len_one(text+start+n);
                    memcpy(alt,text+start,n);alt[n]=0;
                    st=pn_w_text_ex(font,frame,alt,left,y,width,PN_ALIGN_LEFT,0,false);
                    if(st!=PN_OK)return st;
                }
            }
            row+=5;col=0;
            if(pos<d->text_len && text[pos]=='\n')pos++;
            continue;
        }
        char buf[256];size_t n=0,last_space=0;
        int w=0,word_w=0;
        bool wrap=false;
        while(pos+n<end && text[pos+n]!='\n'){
            size_t len=utf8_len_one(text+pos+n);
            if(n+len>=sizeof buf){wrap=true;break;}
            memcpy(buf+n,text+pos+n,len);buf[n+len]=0;
            int candidate=0;
            st=pn_w_text_width_ex(font,buf,(flags&PN_NOTE_BOLD)!=0,&candidate);
            if(st!=PN_OK)return st;
            if(col+candidate>width && (col || n)){
                if(last_space && (unsigned char)text[pos+n]<128){n=last_space;w=word_w;}
                wrap=true;break;
            }
            n+=len;w=candidate;
            if(buf[n-1]==' '){last_space=n;word_w=w;}
        }
        if(frame && n){
            buf[n]=0;
            int baseline=y+(flags&PN_NOTE_SUP?-8:flags&PN_NOTE_SUB?5:0);
            st=pn_w_text_slant_ex(font,frame,buf,left+col,baseline,width-col,PN_ALIGN_LEFT,0,flags&PN_NOTE_BOLD,flags&PN_NOTE_ITALIC);
            if(st!=PN_OK)return st;
            if(run && run->target && !d->parent){
                pn_frame_rect(frame,left+col,baseline+3,w,1,5);
                add_hit(d,left+col,y-28,w,BODY_LINE_PITCH,run);
            }
        }
        pos+=n;col+=w;
        if(wrap){row++;col=0;}
    }
    d->lines=row+(col?1u:0u);
    *next=pos;
    return PN_OK;
}

static pn_status_t prepare(fn_ui_impl_t *d,pn_font_t *font,int fw,int fh){
    if(d->ready && d->frame_width==fw && d->frame_height==fh)return PN_OK;
    if(d->starts && (d->frame_width!=fw || d->frame_height!=fh)){
        d->seek=d->starts[d->page_index];
        d->page_index=0;d->page_count=1;
    }
    d->frame_width=fw;d->frame_height=fh;
    d->ready=false;
    // Reflow only as far as the old first visible byte, retaining the backward path.
    for(;;){
        if(d->page_index+2>d->capacity){
            size_t cap=d->capacity?d->capacity*2:8;
            size_t *starts=pn_alloc_tagged(d->pool,PN_MEM_UI,cap*sizeof *starts);
            if(!starts)return PN_NO_MEMORY;
            if(d->starts)memcpy(starts,d->starts,d->page_count*sizeof *starts);
            else starts[0]=0;
            pn_free(d->starts);d->starts=starts;d->capacity=cap;
        }
        d->width=d->fullscreen?fw:PN_FOOTNOTE_CARD_W;
        d->left=(fw-d->width)/2;
        d->height=d->fullscreen?fh:PN_FOOTNOTE_SHEET_H;
        size_t next=0;
        int original=font->pixels;
        pn_status_t s=layout(d,font,NULL,&next);
        pn_status_t restored=pn_font_size(font,original);
        if(s!=PN_OK || restored!=PN_OK)return s!=PN_OK?s:restored;
        if(next<d->text_len){
            if(next<=d->starts[d->page_index])return PN_LIMIT;
            d->starts[d->page_index+1]=next;
            if(d->page_count<d->page_index+2)d->page_count=d->page_index+2;
        }
        if(next<d->text_len && next<=d->seek){d->page_index++;continue;}
        d->seek=0;
        break;
    }
    if(!d->fullscreen && d->page_count==1 && d->lines<BODY_MAX_LINES)
        d->height=160+(int)d->lines*BODY_LINE_PITCH;
    int margin=fh==684?16:PN_FOOTNOTE_TOP_Y;
    d->sheet_y=d->fullscreen?0:d->meta.marker_y>=fh/2?margin:fh-margin-d->height;
    d->ready=true;
    return PN_OK;
}

/// 绘制清晰 2px 粗关闭叉号图标。/ Draw a crisp 2px-thick close "×" icon.
static void draw_close_x(pn_frame_t *frame,int cx,int cy,int half,uint8_t ink){
    for(int d=-half;d<=half;d++){
        pn_frame_rect(frame,cx+d,cy+d,2,2,ink);
        pn_frame_rect(frame,cx+d,cy-d,2,2,ink);
    }
}

pn_status_t pn_footnote_ui_open(pn_footnote_ui_t *ui,pn_pool_t *pool,const pn_epub_footnote_t *meta,const char *text,size_t text_len){
    if(!ui || !pool || !meta || !text)return PN_INVALID;
    pn_footnote_ui_close(ui);
    fn_ui_impl_t *d=pn_alloc_tagged(pool,PN_MEM_UI,sizeof *d);
    if(!d)return PN_NO_MEMORY;
    memset(d,0,sizeof *d);
    d->meta=*meta;
    // 若标题已展示角标（如“注 [16]”）且注释正文开头重复了同一角标，则剥离冗余前缀。
    // If the header already shows the label (e.g., "注 [16]") and the note body starts with the same label, strip the redundant prefix.
    size_t skip=0;
    while(skip<text_len && (text[skip]==' ' || text[skip]=='\t'))skip++;
    if(meta->label[0]){
        size_t ll=strlen(meta->label);
        if(ll>0 && skip+ll<text_len && !memcmp(text+skip,meta->label,ll)){
            size_t after=skip+ll;
            while(after<text_len){
                unsigned char c=(unsigned char)text[after];
                if(c==' ' || c=='\t' || c==':' || c=='.'){after++;continue;}
                if(after+3<=text_len && (!memcmp(text+after,"\xef\xbc\x9a",3) || !memcmp(text+after,"\xe3\x80\x81",3) || !memcmp(text+after,"\xef\xbc\x8e",3))){after+=3;continue;}
                break;
            }
            if(after<text_len)skip=after;
        }
    }
    d->pool=pool;d->skip=skip;
    size_t copy=text_len-skip;
    if(copy>PN_NOTE_BYTES){
        copy=PN_NOTE_BYTES;
        while(copy && ((unsigned char)text[skip+copy]&0xc0)==0x80)copy--;
        d->meta.truncated=true;
    }
    d->text=pn_alloc_tagged(pool,PN_MEM_UI,copy+4);
    if(!d->text){pn_free(d);return PN_NO_MEMORY;}
    memcpy(d->text,text+skip,copy);
    if(d->meta.truncated){memcpy(d->text+copy,"…",3);copy+=3;}
    d->text[copy]=0;
    d->text_len=copy;
    d->sheet_y=meta->marker_y>=pn_ui_height()/2?PN_FOOTNOTE_TOP_Y:PN_FOOTNOTE_BOTTOM_Y;
    d->height=PN_FOOTNOTE_SHEET_H;d->width=PN_FOOTNOTE_CARD_W;
    d->left=(pn_ui_width()-d->width)/2;
    d->page_count=1;
    ui->impl=d;ui->active=true;
    return PN_OK;
}

static pn_status_t open_note(pn_footnote_ui_t *ui,pn_pool_t *pool,pn_epub_app_t *app,int x,int y,const char *href){
    fn_ui_impl_t *parent=href?ui->impl:NULL;
    pn_epub_footnote_t *m=pn_alloc_tagged(pool,PN_MEM_UI,sizeof *m);
    if(!m)return PN_NO_MEMORY;
    memset(m,0,sizeof *m);
    pn_note_content_t content={0};
    pn_status_t s;
    if(parent){
        m->marker_y=parent->meta.marker_y;
        s=pn_resource_resolve(parent->meta.path,href,m->path,m->fragment);
        if(s==PN_OK && (!*m->fragment || (!strcmp(parent->meta.path,m->path) && !strcmp(parent->meta.fragment,m->fragment))))s=PN_EMPTY;
        if(s==PN_OK)s=pn_epub_note_follow(app,m,&content);
    }else s=pn_epub_note_at(app,x,y,m,&content);
    pn_footnote_ui_t child={0};
    if(s==PN_OK)s=pn_footnote_ui_open(&child,pool,m,content.text,strlen(content.text));
    if(s==PN_OK){
        fn_ui_impl_t *d=child.impl;
        pn_free(content.text);content.text=NULL;
        d->content=content;d->app=app;d->parent=parent;
        if(!parent)pn_footnote_ui_close(ui);
        *ui=child;
    }else pn_note_clear(&content);
    pn_free(m);
    return s;
}
pn_status_t pn_footnote_ui_open_at(pn_footnote_ui_t *ui,pn_pool_t *pool,pn_epub_app_t *app,int x,int y){
    if(!ui || !pool || !app)return PN_INVALID;
    return open_note(ui,pool,app,x,y,NULL);
}

pn_status_t pn_footnote_ui_render(pn_footnote_ui_t *ui,pn_font_t *font,pn_frame_t *frame){
    if(!ui || !ui->impl || !ui->active || !font || !frame || !frame->pixels || !((frame->width==684 && frame->height==1216) || (frame->width==1216 && frame->height==684)))return PN_INVALID;
    fn_ui_impl_t *d=ui->impl;
    pn_status_t s=prepare(d,font,frame->width,frame->height);
    if(s!=PN_OK)return s;
    int cx=d->left,cy=d->sheet_y,cw=d->width,ch=d->height,foot=cy+ch-64;
    if(d->fullscreen || d->zoom)pn_frame_rect(frame,0,0,frame->width,frame->height,PN_UI_PAPER);
    else{
        pn_w_round_fill(frame,cx+4,cy+4,cw,ch,14,11);
        pn_w_round_fill(frame,cx,cy,cw,ch,14,PN_UI_PAPER);
        pn_w_round_stroke(frame,cx,cy,cw,ch,14,1.5f,3);
    }
    if(d->zoom){
        draw_close_x(frame,frame->width-38,34,10,2);
        return draw_image(d,frame,d->zoom->target,16,72,frame->width-32,frame->height-88);
    }
    char title[64];
    snprintf(title,sizeof title,"%s%s",!strncmp(d->meta.label,"注",3) || !strncmp(d->meta.label,"註",3)?"":"注 ",d->meta.label);
    if(d->meta.truncated)snprintf(title,sizeof title,"%s",d->meta.can_jump?"已截断，前往原注":"隐藏原注超长，已截断");
    else if(!d->meta.can_jump && !d->parent)snprintf(title,sizeof title,"注释 · 原文隐藏");
    s=sized_text(font,frame,title,d->meta.truncated?21:28,cx+24,cy+45,cw-250,PN_ALIGN_LEFT,0,true);
    if(s==PN_OK)s=sized_text(font,frame,d->fullscreen?"收起":"全屏",22,cx+cw-178,cy+43,100,PN_ALIGN_CENTER,0,false);
    if(s!=PN_OK)return s;
    draw_close_x(frame,cx+cw-38,cy+34,10,2);
    pn_frame_rect(frame,cx+20,cy+68,cw-40,1,13);
    int original=font->pixels;
    size_t next=0;
    s=layout(d,font,frame,&next);
    pn_status_t restored=pn_font_size(font,original);
    if(s!=PN_OK || restored!=PN_OK)return s!=PN_OK?s:restored;
    pn_frame_rect(frame,cx+20,foot,cw-40,1,11);
    if(d->parent || d->meta.can_jump){
        s=sized_text(font,frame,d->parent?"< 返回":"前往脚注 >",21,cx+20,foot+39,162,PN_ALIGN_CENTER,0,false);
        if(s!=PN_OK)return s;
    }
    if(d->page_count>1){
        bool more=d->page_index+1<d->page_count;
        char pg[24];snprintf(pg,sizeof pg,"%u%s",(unsigned)d->page_index+1,more?" …":"");
        pn_w_icon(frame,PN_ICON_BACK,cx+cw-196,foot+21,22,d->page_index?2:12);
        s=sized_text(font,frame,pg,21,cx+cw-166,foot+40,112,PN_ALIGN_CENTER,PN_UI_MUTED,false);
        pn_w_icon(frame,PN_ICON_CHEVRON,cx+cw-52,foot+21,22,more?2:12);
    }
    return s;
}

pn_status_t pn_footnote_ui_present(pn_footnote_ui_t *ui,pn_pool_t *pool,pn_font_t *font,pn_frame_t *page_frame,pn_reader_present_fn present,void *ctx){
    if(!ui || !ui->impl || !ui->active || !pool || !font || !page_frame || !page_frame->pixels || !((page_frame->width==684 && page_frame->height==1216 && page_frame->stride>=342) || (page_frame->width==1216 && page_frame->height==684 && page_frame->stride>=608)) || !present)return PN_INVALID;
    fn_ui_impl_t *d=ui->impl;
    pn_status_t prepared=prepare(d,font,page_frame->width,page_frame->height);
    if(prepared!=PN_OK)return prepared;
    int sy=d->zoom?0:d->sheet_y;
    unsigned top=(unsigned)(sy>2?sy-2:0);
    unsigned bottom=(unsigned)(sy+(d->zoom?page_frame->height:d->height)+8);
    if(bottom>(unsigned)page_frame->height)bottom=(unsigned)page_frame->height;
    unsigned rows=bottom-top;
    size_t row_bytes=(size_t)page_frame->width/2u;
    uint8_t *saved=pn_alloc_tagged(pool,PN_MEM_FRAME,(size_t)rows*row_bytes);
    if(!saved)return PN_NO_MEMORY;
    for(unsigned y=0;y<rows;y++)memcpy(saved+(size_t)y*row_bytes,page_frame->pixels+(size_t)(top+y)*page_frame->stride,row_bytes);
    pn_status_t status=pn_footnote_ui_render(ui,font,page_frame);
    if(status==PN_OK)status=present(ctx,page_frame,PN_REFRESH_GL16);
    for(unsigned y=0;y<rows;y++)memcpy(page_frame->pixels+(size_t)(top+y)*page_frame->stride,saved+(size_t)y*row_bytes,row_bytes);
    pn_free(saved);
    return status;
}

int pn_footnote_ui_hit(const pn_footnote_ui_t *ui,int x,int y){
    int lw=pn_ui_width(),lh=pn_ui_height();
    if(!ui || !ui->impl || !ui->active || x<0 || x>=lw || y<0 || y>=lh)return -1;
    const fn_ui_impl_t *d=ui->impl;
    int cx=d->left,cy=d->sheet_y,cw=d->width,ch=d->height;
    if(d->zoom)return PN_FNUI_RETURN;
    if(x<cx || x>=cx+cw || y<cy || y>=cy+ch)return PN_FNUI_DISMISS;
    if(y<cy+68){
        if(x>=cx+cw-72)return d->parent?PN_FNUI_RETURN:PN_FNUI_CLOSE;
        return x>=cx+cw-190?PN_FNUI_EXPAND:-1;
    }
    if(y>=cy+ch-64){
        if(x<cx+196)return d->parent?PN_FNUI_RETURN:d->meta.can_jump?PN_FNUI_JUMP:-1;
        if(x>=cx+cw-116)return d->page_index+1<d->page_count?PN_FNUI_NEXT:-1;
        if(x>=cx+cw-216 && d->page_index)return PN_FNUI_PREV;
        return -1;
    }
    for(unsigned i=0;i<d->hit_count;i++){
        const note_hit_t *hit=&d->hits[i];
        if(x>=hit->x && x<hit->x+hit->w && y>=hit->y && y<hit->y+hit->h)return PN_FNUI_TARGET+(int)i;
    }
    if(x<cx+cw/3)return d->page_index?PN_FNUI_BODY_PREV:-1;
    return d->page_index+1<d->page_count?PN_FNUI_BODY_NEXT:-1;
}

static void release_card(fn_ui_impl_t *d){
    pn_note_clear(&d->content);
    pn_free(d->starts);pn_free(d->text);pn_free(d);
}

pn_status_t pn_footnote_ui_action(pn_footnote_ui_t *ui,int cmd){
    fn_ui_impl_t *d=ui?ui->impl:NULL;
    if(!d)return PN_INVALID;
    if(cmd==PN_FNUI_RETURN){
        if(d->zoom)d->zoom=NULL;
        else if(d->parent){ui->impl=d->parent;release_card(d);}
        else return PN_EMPTY;
    }else if(cmd==PN_FNUI_EXPAND){
        if(d->starts)d->seek=d->starts[d->page_index];
        d->fullscreen=!d->fullscreen;d->page_index=0;d->page_count=1;d->ready=false;
    }else if(cmd>=PN_FNUI_TARGET && (unsigned)(cmd-PN_FNUI_TARGET)<d->hit_count){
        const pn_note_run_t *run=d->hits[cmd-PN_FNUI_TARGET].run;
        if(run->flags&PN_NOTE_IMAGE)d->zoom=run;
        else if(!d->parent)return open_note(ui,d->pool,d->app,0,0,run->target);
        else return PN_EMPTY;
    }else return PN_INVALID;
    return PN_OK;
}

pn_status_t pn_footnote_ui_step(pn_footnote_ui_t *ui,int delta){
    if(!ui || !ui->impl || !ui->active)return PN_INVALID;
    fn_ui_impl_t *d=ui->impl;
    if(delta<0){
        if(d->page_index==0)return PN_EMPTY;
        d->ready=false;d->page_index--;return PN_OK;
    }
    if(delta>0){
        if(d->page_index+1>=d->page_count)return PN_EMPTY;
        d->ready=false;d->page_index++;return PN_OK;
    }
    return PN_EMPTY;
}

const pn_epub_footnote_t *pn_footnote_ui_meta(const pn_footnote_ui_t *ui){
    return (ui && ui->impl && ui->active)?&((const fn_ui_impl_t *)ui->impl)->meta:NULL;
}
const char *pn_footnote_ui_text(const pn_footnote_ui_t *ui){
    return (ui && ui->impl && ui->active)?((const fn_ui_impl_t *)ui->impl)->text:NULL;
}
size_t pn_footnote_ui_page_index(const pn_footnote_ui_t *ui){
    return (ui && ui->impl && ui->active)?((const fn_ui_impl_t *)ui->impl)->page_index:0;
}
size_t pn_footnote_ui_page_count(const pn_footnote_ui_t *ui){
    return (ui && ui->impl && ui->active)?((const fn_ui_impl_t *)ui->impl)->page_count:0;
}
int pn_footnote_ui_sheet_y(const pn_footnote_ui_t *ui){
    return (ui && ui->impl && ui->active)?((const fn_ui_impl_t *)ui->impl)->sheet_y:0;
}

void pn_footnote_ui_close(pn_footnote_ui_t *ui){
    if(!ui)return;
    while(ui->impl){fn_ui_impl_t *d=ui->impl;ui->impl=d->parent;release_card(d);}
    ui->impl=NULL;
    ui->active=false;
}
