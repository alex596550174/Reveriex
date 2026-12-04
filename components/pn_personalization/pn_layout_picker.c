/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_layout_picker.h"
#include "pn_widgets.h"
#include "pn_style_fonts.h"
#include "pn_paper.h"
#include <stdio.h>
#include <string.h>

enum {LIST_Y=208,ROW=112,FOOT=1076,KB=716,EDIT_BUTTON=578};
static pn_status_t verify_assets(const pn_layout_profile_t *v,pn_pool_t *pool,pn_media_t *assets,pn_media_t *state,const char *root){
    const pn_style_t *s=&v->style;
    bool special=pn_style_font_selected(&s->chapter_font) || ((s->quote_flags&PN_STYLE_QUOTE_ENABLED) && pn_style_font_selected(&s->quote_font));
    if(!special && s->background!=PN_READING_BACKGROUND_EXTERNAL && v->fonts.primary.kind==PN_FONT_RESIDENT && v->fonts.fallback.kind==PN_FONT_RESIDENT)return PN_OK;
    if(!assets)return PN_STALE_MEDIA;
    pn_media_lease_t lease;pn_status_t st=pn_media_acquire(assets,PN_MEDIA_READ,&lease);if(st!=PN_OK)return st;
    st=pn_font_reference_verify_pooled(pool,&v->fonts.primary,assets,&lease);
    if(st==PN_OK)st=pn_font_reference_verify_pooled(pool,&v->fonts.fallback,assets,&lease);
    if(st==PN_OK && special){
        pn_media_lease_t guard;st=pn_media_acquire(state,PN_MEDIA_READ,&guard);
        if(st==PN_OK){
            pn_style_fonts_t faces={0};st=pn_style_fonts_prepare(&faces,s,pool,assets,&lease,state,&guard,root);
            if(st==PN_OK && ((pn_style_font_selected(&s->chapter_font) && !faces.assets[0].impl) ||
               ((s->quote_flags&PN_STYLE_QUOTE_ENABLED) && pn_style_font_selected(&s->quote_font) && !faces.assets[1].impl)))st=PN_STALE_JOB;
            pn_style_fonts_close(&faces);(void)pn_media_release(state,&guard);
        }
    }
    if(st==PN_OK && s->background==PN_READING_BACKGROUND_EXTERNAL){
        pn_paper_t paper={0};st=pn_paper_open(&paper,pool,assets,&lease,s);pn_paper_close(&paper);
    }
    (void)pn_media_release(assets,&lease);return st;
}
pn_status_t pn_layout_picker_event(pn_layout_picker_t *p,int cmd,pn_pool_t *pool,pn_media_t *state,const char *root,pn_media_t *assets,const pn_book_id_t *book,pn_layout_capture_fn capture,void *ctx,bool *installed){
    *installed=false;
    if(cmd==PN_LPICK_OPEN){
        *p=(pn_layout_picker_t){.active=true};
        for(unsigned i=0;i<PN_LAYOUT_SLOTS;i++){
            pn_status_t s=pn_layout_name(state,root,i,p->names[i]);
            if(s!=PN_OK && s!=PN_EMPTY){p->notice="无法读取方案，请返回后重试";return s;}
        }
        p->ready=true;return PN_OK;
    }
    if(!p->active)return PN_EMPTY;
    if(cmd==PN_LPICK_BACK){
        if(p->editing)p->editing=false;else p->active=false;
        p->notice=NULL;return PN_OK;
    }
    if(!p->ready)return PN_EMPTY;
    char *name=p->names[p->slot];p->notice=NULL;
    if(p->editing){
        if(cmd==PN_LPICK_CLEAR){p->edit[0]=0;pn_keyboard_apply(&p->kb,PN_KB_IME_CLEAR,p->edit,sizeof p->edit,sizeof p->edit-1);return PN_OK;}
        if(cmd>=PN_LPICK_KEY-64 && cmd<=PN_LPICK_KEY+126){
            (void)pn_keyboard_apply(&p->kb,cmd-PN_LPICK_KEY,p->edit,sizeof p->edit,sizeof p->edit-1);return PN_OK;
        }
        if(cmd!=PN_LPICK_CONFIRM)return PN_EMPTY;
        pn_keyboard_flush(&p->kb,p->edit,sizeof p->edit,sizeof p->edit-1);
        if(!*p->edit || strspn(p->edit," ")==strlen(p->edit)){p->notice="请输入方案名";return PN_OK;}
    }else{
        if(cmd>=PN_LPICK_SLOT && cmd<PN_LPICK_SLOT+PN_LAYOUT_SLOTS){p->slot=(unsigned)(cmd-PN_LPICK_SLOT);return PN_OK;}
        if(cmd==PN_LPICK_SAVE || (cmd==PN_LPICK_RENAME && *name)){
            p->editing=true;p->renaming=cmd==PN_LPICK_RENAME;
            if(*name)strcpy(p->edit,name);else snprintf(p->edit,sizeof p->edit,"排版%u",p->slot+1);
            pn_keyboard_reset(&p->kb);pn_keyboard_set_ime(&p->kb,true,true);return PN_OK;
        }
        if(cmd!=PN_LPICK_LOAD || !*name)return PN_EMPTY;
    }
    pn_status_t s;
    if(p->editing && p->renaming)s=pn_layout_rename(state,root,p->slot,p->edit);
    else{
        pn_layout_profile_t *v=pn_alloc_tagged(pool,PN_MEM_UI,sizeof *v);
        if(!v){p->notice="内存不足，请重试";return PN_NO_MEMORY;}
        *v=(pn_layout_profile_t){0};
        if(p->editing){
            s=capture(ctx,v);
            if(s==PN_OK)s=pn_layout_save(state,root,pool,p->slot,p->edit,v);
        }else{
            s=pn_layout_load(state,root,pool,p->slot,v);
            if(s==PN_OK){
                s=verify_assets(v,pool,assets,state,root);
                if(s!=PN_OK)p->notice="请检查方案使用的字体或背景文件";
            }
            if(s==PN_OK)s=pn_layout_install(state,root,pool,book,v);
        }
        pn_free(v);
    }
    if(s!=PN_OK){if(!p->notice)p->notice="操作失败，请检查存储后重试";return s;}
    if(p->editing){strcpy(name,p->edit);p->editing=false;p->notice="已保存";}
    else{p->active=false;*installed=true;}
    return PN_OK;
}
int pn_layout_picker_hit(const pn_layout_picker_t *p,int x,int y){
    if(pn_w_header_hit(x,y,false)==1)return PN_LPICK_BACK;
    if(!p->ready)return -1;
    if(p->editing){
        int k=pn_keyboard_hit(&p->kb,KB,x,y);if(k!=PN_KB_NONE)return PN_LPICK_KEY+k;
        if(y>=EDIT_BUTTON && y<EDIT_BUTTON+88 && x>=32 && x<652)return x<240?PN_LPICK_CLEAR:x>=256?PN_LPICK_CONFIRM:-1;
    }else if(x>=32 && x<652){
        if(y>=LIST_Y && y<LIST_Y+ROW*PN_LAYOUT_SLOTS && (y-LIST_Y)%ROW<ROW-12)return PN_LPICK_SLOT+(y-LIST_Y)/ROW;
        if(y>=FOOT && y<FOOT+88){
            if(x<220)return p->names[p->slot][0]?PN_LPICK_RENAME:-1;
            if(x>=232 && x<430)return PN_LPICK_SAVE;
            if(x>=442 && p->names[p->slot][0])return PN_LPICK_LOAD;
        }
    }
    return -1;
}
pn_status_t pn_layout_picker_draw(const pn_layout_picker_t *p,pn_font_t *font,pn_frame_t *f,bool book){
    int old=font->pixels;pn_status_t s=pn_w_header(font,f,"< 返回",p->editing?"方案名称":"我的排版方案",NULL);
    if(s==PN_OK)s=pn_font_size(font,26);
    if(p->editing){
        pn_w_round_stroke(f,32,190,620,90,14,2,PN_UI_STROKE);
        if(s==PN_OK)s=pn_w_input_text(font,f,p->edit,52,248,580);
        if(s==PN_OK)s=pn_w_text(font,f,p->notice?p->notice:"可以输入中文或英文名称",40,332,600,PN_ALIGN_LEFT);
        if(s==PN_OK)s=pn_w_button(font,f,"清空",32,EDIT_BUTTON,208,88,0);
        const char *label=p->renaming?"保存名称":p->names[p->slot][0]?"覆盖此方案":"保存方案";
        if(s==PN_OK)s=pn_w_button(font,f,label,256,EDIT_BUTTON,396,88,PN_W_SELECTED);
        if(s==PN_OK)s=pn_keyboard_render(&p->kb,font,f,KB);
    }else{
        if(s==PN_OK)s=pn_w_group(font,f,book?"载入到本书":"载入为全局默认",176);
        for(unsigned i=0;i<PN_LAYOUT_SLOTS && s==PN_OK;i++){
            char empty[48];snprintf(empty,sizeof empty,"排版%u · 空位",i+1);
            s=pn_w_button(font,f,*p->names[i]?p->names[i]:empty,32,LIST_Y+i*ROW,620,ROW-12,p->slot==i?PN_W_SELECTED:0);
        }
        if(s==PN_OK && p->notice)s=pn_w_text(font,f,p->notice,32,990,620,PN_ALIGN_CENTER);
        bool used=*p->names[p->slot]!=0;
        if(s==PN_OK)s=pn_w_button(font,f,"改名",32,FOOT,188,88,used?0:PN_W_DISABLED);
        if(s==PN_OK)s=pn_w_button(font,f,"保存当前",232,FOOT,198,88,p->ready?0:PN_W_DISABLED);
        if(s==PN_OK)s=pn_w_button(font,f,"载入",442,FOOT,210,88,used?PN_W_SELECTED:PN_W_DISABLED);
    }
    pn_status_t restore=pn_font_size(font,old);return s==PN_OK?restore:s;
}
