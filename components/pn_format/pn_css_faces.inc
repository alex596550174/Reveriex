/* SPDX-License-Identifier: Apache-2.0 */
/* References are one-based manifest indices. No filesystem or network URLs. */
static void family_range(const char **v,size_t *n){
    while(*n && css_space(**v)){(*v)++;(*n)--;}
    while(*n && css_space((*v)[*n-1]))(*n)--;
    if(*n>=2 && (**v==39 || **v==34) && (*v)[*n-1]==**v){(*v)++;*n-=2;}
}
static uint16_t css_family(sheet_t *sheet,const char *v,size_t n){
    if(!sheet)return 0;
    while(n){
        size_t i=0;while(i<n && v[i]!=',')i++;
        const char *name=v;size_t len=i;family_range(&name,&len);
        for(unsigned j=0;j<sheet->faces;j++)
            if(len==sheet->face[j].len && !memcmp(name,sheet->face[j].name,len))return sheet->face[j].ref;
        if(i==n)break;
        v+=i+1;n-=i+1;
    }
    return 0;
}
static void css_register_face(sheet_t *sheet,const char *base,char *body){
    if(!sheet->epub || sheet->faces>=8)return;
    const char *family=NULL;size_t len=0;char *src=NULL;
    for(char *s=body;*s;){
        char *end=strchr(s,';');if(end)*end=0;
        char *colon=strchr(s,':');
        if(colon && css_word(s,(size_t)(colon-s),"font-family")){family=colon+1;len=strlen(family);family_range(&family,&len);}
        if(colon && css_word(s,(size_t)(colon-s),"src"))src=colon+1;
        if(!end)break;
        s=end+1;
    }
    if(!family || !len || len>96 || !src)return;
    pn_epub_item_t *item=pn_alloc_tagged(sheet->pool,PN_MEM_DOCUMENT,sizeof *item);
    if(!item)return;
    for(unsigned attempt=0;attempt<4 && (src=strstr(src,"url("));attempt++){
        src+=4;char *end=strchr(src,')');if(!end)break;
        const char *name=src;size_t n=(size_t)(end-src);src=end+1;family_range(&name,&n);
        if(n<5 || n>=PN_ZIP_PATH_MAX || (!css_word(name+n-4,4,".ttf") && !css_word(name+n-4,4,".otf")))continue;
        char path[PN_ZIP_PATH_MAX],fragment[PN_RESOURCE_FRAGMENT_MAX];
        char *url=(char *)name;url[n]=0;
        if(pn_resource_resolve(base,url,path,fragment)!=PN_OK || *fragment)continue;
        for(unsigned i=0;i<PN_EPUB_ITEMS_MAX && pn_epub_manifest(sheet->epub,i,item)==PN_OK;i++){
            if(strcmp(item->path,path) || item->unpacked<12 || item->unpacked>512u*1024u)continue;
            unsigned j=sheet->faces++;
            sheet->face[j].name=family;sheet->face[j].len=len;sheet->face[j].ref=(uint16_t)(i+1);
            pn_free(item);return;
        }
    }
    pn_free(item);
}
