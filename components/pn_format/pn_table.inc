/* SPDX-License-Identifier: Apache-2.0 */
/* A bounded first-row lookahead. Never retain borrowed strings. Complex
   first rows degrade to stacked cells until the column count is known. */
static unsigned table_span(const char *value){
    if(!value)return 1;
    unsigned n=0;
    while(*value>='0' && *value<='9'){n=n*10+(*value++-'0');if(n>32)return 32;}
    return n?n:1;
}
static void table_width(table_t *t,pn_xhtml_style_t *s){
    if(t->columns<2 || t->columns>12 || !s->cell || !s->span || s->cell+s->span-1>t->columns)return;
    unsigned sum=0,before=0,end=0;
    for(unsigned i=0;i<t->columns;i++){
        if(i+1==s->cell)before=sum;
        sum+=8+t->weight[i];
        if(i+1==(unsigned)s->cell+s->span-1)end=sum;
    }
    s->share_left=(uint8_t)(240*before/sum);
    s->share=(uint8_t)(240*end/sum-s->share_left);
}
static void table_start(parser_t *p,frame_t *f,const char *tag,const char *const *attrs){
    table_t *t=&p->table;
    if(!strcmp(tag,"table")){if(!t->depth){*t=(table_t){.depth=p->depth};}return;}
    if(!t->depth)return;
    if(!strcmp(tag,"caption")){f->style.bold=true;f->style.align=PN_XHTML_ALIGN_CENTER;f->style.page_break[1]=1;}
    if(!strcmp(tag,"tr")){
        t->col=0;t->row++;f->style.cell=255;f->style.avoid_break=true;
        for(unsigned i=0;i<12;i++)if(t->busy[i])t->busy[i]--;
    }
    if(strcmp(tag,"td") && strcmp(tag,"th"))return;
    while(t->col<12 && t->busy[t->col])t->col++;
    unsigned span=table_span(attr(attrs,"colspan")),rows=table_span(attr(attrs,"rowspan"));
    f->style.span=(uint8_t)span;f->style.cell=(uint8_t)(t->col<12?t->col+1:13);
    f->style.columns=(uint8_t)t->columns;
    table_width(t,&f->style);
    f->style.bold|=!strcmp(tag,"th");f->style.length[0]=1;
    f->style.align=PN_XHTML_ALIGN_LEFT;
    t->header=!strcmp(tag,"th");
    for(unsigned i=t->col;i<12 && i<t->col+span;i++)t->busy[i]=(uint8_t)rows;
    if(t->col<13)t->col+=span;
}
static pn_status_t table_send(parser_t *p,pn_xhtml_event_t *e){
    table_t *t=&p->table;
    if(!t->depth || !t->row)return send_raw(p,e);
    unsigned cell=e->style.cell;
    if(t->row==1 && cell && cell<=12 && e->kind==PN_XHTML_TEXT && t->weight[cell-1]<8)t->weight[cell-1]++;
    if(t->header && cell && cell<=12 && e->kind==PN_XHTML_TEXT && t->len[cell-1]<16)
        t->labels[cell-1][t->len[cell-1]++]=e->codepoint;
    bool close=cell==255 && e->kind==PN_XHTML_BLOCK_CLOSE;
    if(close && t->col>t->columns)t->columns=t->col>12?13:t->col;
    if(t->row==1 && !t->overflow){
        if(!close && !e->value && !e->alt && t->count<64){t->pending[t->count++]=*e;return PN_OK;}
        t->overflow=true;
        for(unsigned i=0;i<t->count;i++){
            pn_xhtml_event_t *prev=&t->pending[i];prev->style.columns=(uint8_t)t->columns;table_width(t,&prev->style);
            pn_status_t s=send_raw(p,prev);if(s!=PN_OK)return s;
        }
        t->count=0;
    }
    return send_raw(p,e);
}
