/* SPDX-License-Identifier: Apache-2.0 */
/* At most two small, CRC-verified faces per book. Never written to a file. */
static void book_faces_close(app_t *a){
    for(unsigned i=0;i<2;i++){
        pn_font_close(&a->faces[i].font);pn_free(a->faces[i].data);
        a->faces[i]=(book_face_t){0};
    }
}
static pn_status_t face_read(void *ctx,uint64_t off,uint8_t *out,size_t cap,size_t *n){
    book_face_t *b=ctx;*n=0;
    if(off>=b->size)return PN_EMPTY;
    if(cap>b->size-off)cap=b->size-off;
    memcpy(out,b->data+off,cap);*n=cap;return PN_OK;
}
static bool face_load(app_t *a,book_face_t *b,uint16_t ref){
    pn_epub_item_t *item=pn_alloc_tagged(a->pool,PN_MEM_DOCUMENT,sizeof *item);
    if(!item)return false;
    pn_zip_stream_t stream={0};
    bool ok=pn_epub_manifest(&a->epub,ref-1,item)==PN_OK && item->unpacked>=12 && item->unpacked<=512u*1024u &&
        pn_epub_resource_open(&a->epub,item->path,&stream)==PN_OK;
    if(ok){b->size=(size_t)item->unpacked;b->data=pn_alloc_tagged(a->pool,PN_MEM_FONT,b->size);ok=b->data!=NULL;}
    pn_free(item);
    size_t at=0;
    while(ok && at<b->size){
        size_t n=0;ok=pn_zip_stream_read(&stream,b->data+at,b->size-at,&n)==PN_OK && n>0;
        at+=n;
    }
    if(ok && !pn_zip_stream_verified(&stream)){
        uint8_t extra;size_t n=0;ok=pn_zip_stream_read(&stream,&extra,1,&n)==PN_EMPTY && !n;
    }
    ok=ok && pn_zip_stream_verified(&stream) && (!memcmp(b->data,"OTTO",4) || !memcmp(b->data,"\0\1\0\0",4));
    pn_zip_stream_close(&stream);
    if(!ok){pn_free(b->data);b->data=NULL;}
    return ok;
}
static pn_font_t *book_face(app_t *a,uint16_t ref,uint32_t cp){
    if(!ref || pn_font_codepoint_ignored(cp))return NULL;
    int32_t advance;
    if(pn_font_advance(body(a),cp,&advance)!=PN_EMPTY)return NULL;
    /* A corrupt resource must not permanently occupy a slot. */
    for(unsigned i=0;i<2;i++)if(a->faces[i].ref==ref && !a->faces[i].font.impl)return NULL;
    for(unsigned i=0;i<2;i++)if(a->faces[i].ref!=ref && !a->faces[i].font.impl)a->faces[i].ref=0;
    for(unsigned i=0;i<2;i++){
        book_face_t *b=&a->faces[i];
        if((b->ref && b->ref!=ref) || (!i && a->faces[1].ref==ref))continue;
        if(!b->ref){
            b->ref=ref;
            if(!face_load(a,b,ref))return NULL;
            pn_text_source_t src={b,b->size,face_read,NULL};
            if(pn_font_open_direct(&b->font,a->pool,&src,body(a)->pixels)!=PN_OK){pn_free(b->data);b->data=NULL;return NULL;}
        }
        if(!b->font.impl || pn_font_size(&b->font,body(a)->pixels)!=PN_OK ||
           pn_font_weight(&b->font,pn_font_weight_level(body(a)))!=PN_OK ||
           pn_font_clarity(&b->font,pn_font_clarity_level(body(a)))!=PN_OK)return NULL;
        return &b->font;
    }
    return NULL;
}
