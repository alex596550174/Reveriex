/* SPDX-License-Identifier: Apache-2.0 */
/* Signed lengths in 1/32 em, 1/8 px, or 1/16 percent. Zero is unset. */
static bool css_space(char);
static bool css_unit(const char *s,size_t n,bool unitless,int16_t *out){
    while(n && css_space(*s)){s++;n--;}
    while(n && css_space(s[n-1]))n--;
    if(!n)return false;
    bool neg=*s=='-';
    if(neg || *s=='+'){n--;s++;}
    unsigned value=0,div=1;bool dot=false,digit=false;
    while(n){
        if(*s=='.' && !dot)dot=true;
        else if(*s>='0' && *s<='9'){
            digit=true;
            if(div<1000){value=value*10+(*s-'0');if(value>1000000)return false;if(dot)div*=10;}
        }else break;
        n--;s++;
    }
    if(!digit)return false;
    int unit=css_word(s,n,"em") || (!n && (unitless || !value))?0:css_word(s,n,"px")?1:css_word(s,n,"%")?2:css_word(s,n,"rem")?3:-1;
    if(unit<0)return false;
    int v=(int)((value*(unit==1?8u:unit==2?16u:32u)+div/2)/div);
    if(v>8190)v=8190;
    *out=(int16_t)((neg?-1:1)*(v*4+unit+1));return true;
}
static void css_text(pn_xhtml_style_t *s,cascade_t *c,const char *key,size_t len,const char *v,size_t n,uint32_t rank){
    static const char *names[]={"text-indent","font-size","line-height","letter-spacing","margin-top","margin-right","margin-bottom","margin-left","padding-top","padding-right","padding-bottom","padding-left"};
    while(n && css_space(*v)){v++;n--;}
    while(n && css_space(v[n-1]))n--;
    for(unsigned i=0;i<12;i++){
        if(!css_word(key,len,names[i]))continue;
        int16_t val=0;
        if(rank>=c->rank[i+12] && (css_unit(v,n,i==2,&val) || ((i==2 || i==3) && css_word(v,n,"normal")))){
            if((i==1 || i==2) && val<0)return;
            s->length[i]=val;c->rank[i+12]=rank;
        }
        return;
    }
    if(css_word(key,len,"margin") || css_word(key,len,"padding")){
        unsigned base=css_word(key,len,"margin")?4:8,count=0;
        int16_t vals[4]={0};
        while(n){
            size_t end=0;while(end<n && !css_space(v[end]))end++;
            if(count==4 || (!css_unit(v,end,false,&vals[count]) && !css_word(v,end,"auto")))return;
            count++;n-=end;v+=end;while(n && css_space(*v)){v++;n--;}
        }
        if(!count)return;
        if(count<2)vals[1]=vals[0];
        if(count<3)vals[2]=vals[0];
        if(count<4)vals[3]=vals[1];
        for(unsigned i=0;i<4;i++)if(rank>=c->rank[12+base+i]){s->length[base+i]=vals[i];c->rank[12+base+i]=rank;}
        return;
    }
    for(unsigned i=0;i<2;i++){
        if(rank>=c->rank[24+i] && (css_word(key,len,i?"break-after":"break-before") || css_word(key,len,i?"page-break-after":"page-break-before"))){
            int mode=css_word(v,n,"auto")?0:css_word(v,n,"avoid") || css_word(v,n,"avoid-page")?1:
                css_word(v,n,"always") || css_word(v,n,"page") || css_word(v,n,"left") || css_word(v,n,"right")?2:-1;
            if(mode>=0){s->page_break[i]=(uint8_t)mode;c->rank[24+i]=rank;}
        }
        if(rank>=c->rank[26+i] && css_word(key,len,i?"widows":"orphans") && n && n<=2){
            unsigned num=0;
            for(size_t j=0;j<n;j++){if(v[j]<'0'||v[j]>'9')return;num=num*10+(v[j]-'0');}
            if(num){s->min_lines[i]=(uint8_t)(num>8?8:num);c->rank[26+i]=rank;}
        }
    }
    if(rank>=c->rank[28] && (css_word(key,len,"border") || css_word(key,len,"border-top") || css_word(key,len,"border-width") || css_word(key,len,"border-top-width"))){
        size_t end=0;while(end<n && !css_space(v[end]))end++;
        int16_t val=0;int px=css_unit(v,end,false,&val)?pn_css_px(val,16,16,16):1;
        if(css_word(v,end,"none") || css_word(v,end,"hidden"))px=0;
        s->rule=(uint8_t)(px<=0?255:px>8?8:px);c->rank[28]=rank;
    }
}
