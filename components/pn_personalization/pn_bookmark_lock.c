/* SPDX-License-Identifier: Apache-2.0
 * 中文：书签锁屏和离线黄历；所有数据均由控制层提供。/ English: bookmark lock and offline Chinese almanac; all data comes from controllers.
 */
#include "pn_bookmark_lock.h"
#include "pn_chinese_calendar.h"
#include "pn_brand.h"
#include "pn_widgets.h"
#include "pn_builtin_art.h"
#include <stdio.h>
#include <math.h>
#include <inttypes.h>
#include <string.h>

void pn_bookmark_lock_from_recent(pn_bookmark_lock_t *lock,const pn_catalog_item_t *last){
    *lock=(pn_bookmark_lock_t){.battery=-1};
    lock->progress_known=last->has_progress && last->progress<=10000;
    if(lock->progress_known)lock->basis=last->progress;
    if(!*last->name || strlen(last->name)>=sizeof lock->book.title){strcpy(lock->book.title,"最近阅读书籍");return;}
    strcpy(lock->book.title,last->name);
    char *dot=strrchr(lock->book.title,'.');if(dot && dot!=lock->book.title)*dot=0;
}

unsigned pn_bookmark_lock_month_days(unsigned year,unsigned month){
    static const unsigned days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if(year<1970 || year>2100 || !month || month>12)return 0;
    return days[month-1]+(month==2 && year%4==0 && (year%100!=0 || year%400==0));
}
bool pn_bookmark_lock_date(uint32_t utc,unsigned *year,unsigned *month,unsigned *day,unsigned *weekday){
    if(!year || !month || !day || !weekday)return false;
    uint64_t days=((uint64_t)utc+8u*3600u)/86400u;unsigned week=(unsigned)((days+3u)%7u),y=1970,m=1;
    while(y<=2100){unsigned n=365+(y%4==0 && (y%100!=0 || y%400==0));if(days<n)break;days-=n;y++;}
    if(y>2100)return false;
    while(m<12 && days>=pn_bookmark_lock_month_days(y,m)){days-=pn_bookmark_lock_month_days(y,m);m++;}
    *year=y;*month=m;*day=(unsigned)days+1;*weekday=week;return true;
}
static void format_hm(char *out,size_t cap,uint64_t ms){
    uint64_t mins=ms/60000u;
    snprintf(out,cap,"%" PRIu64 ":%02u",mins/60u,(unsigned)(mins%60u));
}
static pn_status_t text(pn_font_t *font,pn_frame_t *frame,const char *value,int size,int x,int y,int width,pn_align_t align,bool bold){
    pn_status_t status=pn_font_size(font,size);return status==PN_OK?pn_w_text_ex(font,frame,value,x,y,width,align,0,bold):status;
}

/// 书封沿纸片倾斜，双线性取样避免放大阶梯。 / Tilt the cover with the paper and bilinearly sample to avoid jagged enlargement.
static void cover_paint(pn_frame_t *frame,const pn_frame_t *cover){
    const float c=0.991445f,s=-0.130526f;
    // 按宽适配，保留来源比例，纸片内留白不拉伸书封。 / Fit the width and preserve the source aspect, leaving paper margins without stretching the cover.
    const float height=176.0f*cover->height/cover->width;
    for(int y=135;y<454;y++)for(int x=425;x<680;x++){
        float dx=x-552.0f,dy=y-295.0f,u=(c*dx+s*dy)/176.0f+0.5f,v=(-s*dx+c*dy)/height+0.5f;
        if(u<0 || u>=1 || v<0 || v>=1)continue;
        float sx=u*(cover->width-1),sy=v*(cover->height-1);int ix=(int)sx,iy=(int)sy;
        int nx=ix+1<cover->width?ix+1:ix,ny=iy+1<cover->height?iy+1:iy;float fx=sx-ix,fy=sy-iy;
        float top=pn_frame_get(cover,ix,iy)*(1-fx)+pn_frame_get(cover,nx,iy)*fx;
        float bottom=pn_frame_get(cover,ix,ny)*(1-fx)+pn_frame_get(cover,nx,ny)*fx;
        pn_frame_pixel(frame,x,y,(uint8_t)(top*(1-fy)+bottom*fy+0.5f));
    }
}
/// 盒子缩放绘制横屏明信片书封。/ Box-scale a book cover cleanly into the landscape postcard frame.
static void postcard_cover_blit(pn_frame_t *frame,const pn_frame_t *cover,int x,int y,int w,int h){
    if(!frame || !cover || !cover->pixels || cover->width<1 || cover->height<1 || w<4 || h<4)return;
    pn_w_round_fill(frame,x+4,y+6,w-2,h-2,6,13);
    for(int dy=0;dy<h;dy++){
        int y0=dy*cover->height/h,y1=(dy+1)*cover->height/h;if(y1<=y0)y1=y0+1;
        for(int dx=0;dx<w;dx++){
            int x0=dx*cover->width/w,x1=(dx+1)*cover->width/w;if(x1<=x0)x1=x0+1;
            unsigned sum=0,n=0;
            for(int sy=y0;sy<y1;sy++)for(int sx=x0;sx<x1;sx++){sum+=pn_frame_get(cover,sx,sy);n++;}
            pn_frame_pixel(frame,x+dx,y+dy,(uint8_t)((sum+n/2)/n));
        }
    }
    pn_w_mask_corners(frame,x,y,w,h,6,15);
    pn_w_round_stroke(frame,x,y,w,h,6,1.5f,4);
}
static const char *postcard_quote(const pn_bookmark_lock_t *s,unsigned year,unsigned month,unsigned day){
    static const char *const quotes[]={
        "静以修身，俭以养德。非淡泊无以明志，非宁静无以致远。",
        "开卷有益。读书破万卷，下笔如有神。",
        "腹有诗书气自华，最是书香能致远。",
        "山高月小，水落石出；清风徐来，水波不兴。",
        "旧书不厌百回读，熟读深思子自知。",
        "行万里路，读万卷书，方见天地宽广。"
    };
    if(s->quote[0])return s->quote;
    unsigned seed=year*37u+month*13u+day;
    for(const unsigned char *p=(const unsigned char *)s->book.title;*p;p++)seed=seed*31u+*p;
    return quotes[seed%(sizeof quotes/sizeof *quotes)];
}
/// 横屏本地书签锁屏：明信片版式（左半月历 + 右半当前书封面/进度/金句）。
/// Landscape local bookmark lockscreen: postcard layout (left monthly calendar + right book cover/progress/quote).
static pn_status_t render_landscape_bookmark(const pn_bookmark_lock_t *s,const pn_frame_t *cover,pn_font_t *font,pn_frame_t *frame){
    int original=font->pixels;pn_status_t status=PN_OK;char line[160];unsigned year=0,month=0,day=0,weekday=0;
    pn_frame_clear(frame,15);
    // 明信片双线外框与居中虚线分隔 / Postcard double border and center dashed divider
    pn_w_round_stroke(frame,24,24,1168,636,14,2.0f,2);
    pn_w_round_stroke(frame,32,32,1152,620,10,1.0f,11);
    for(int y=54;y<630;y+=12)pn_frame_rect(frame,608,y,1,6,10);
    pn_frame_t default_cover;if(!cover && *s->book.title && pn_builtin_cover_frame(s->book.title,&default_cover)==PN_OK)cover=&default_cover;
    bool dated=s->date_known && pn_bookmark_lock_date(s->utc,&year,&month,&day,&weekday);
    static const char *const wdays[7]={"一","二","三","四","五","六","日"};
#define LTEXT(value,size,x,y,width,align,bold) do {if(status==PN_OK)status=text(font,frame,value,size,x,y,width,align,bold);}while(0)
    // ================= 左半区：月历 + 黄历 + 本周阅读统计 / Left half: Monthly Calendar + Almanac =================
    LTEXT(PN_BRAND_NAME " · 阅读月历",20,54,70,320,PN_ALIGN_LEFT,true);
    if(s->battery>=0)snprintf(line,sizeof line,"电量 %d%%",s->battery);else snprintf(line,sizeof line,"电量 —");
    LTEXT(line,19,430,70,152,PN_ALIGN_RIGHT,false);
    pn_frame_rect(frame,54,84,528,1,12);
    if(dated){
        snprintf(line,sizeof line,"%02u",day);
        LTEXT(line,64,54,168,108,PN_ALIGN_LEFT,true);
        snprintf(line,sizeof line,"%04u 年 %u 月 · 星期%s",year,month,wdays[weekday]);
        LTEXT(line,23,168,132,306,PN_ALIGN_LEFT,true);
        pn_chinese_calendar_t cal;
        if(pn_chinese_calendar_lookup(year,month,day,&cal)==PN_OK){
            snprintf(line,sizeof line,"%.48s · %.64s",cal.lunar,*cal.festival?cal.festival:(*cal.term?cal.term:cal.ganzhi));
            LTEXT(line,20,168,168,306,PN_ALIGN_LEFT,false);
            // 邮戳风格农历印章框（仅取节气名避免截断省略号）/ Postmark-style almanac stamp box (short term name only to avoid ellipsis)
            pn_w_round_stroke(frame,482,98,100,88,10,1.5f,4);
            pn_w_round_stroke(frame,486,102,92,80,8,1.0f,10);
            LTEXT(cal.lunar,18,488,136,88,PN_ALIGN_CENTER,true);
            char short_term[24]="宜读书";
            if(*cal.term){
                size_t k=0;
                while(cal.term[k] && cal.term[k]!=' ' && k+1<sizeof short_term){short_term[k]=cal.term[k];k++;}
                short_term[k]=0;
            }
            LTEXT(short_term,17,488,166,88,PN_ALIGN_CENTER,false);
        }else{
            LTEXT("本地书签月历",20,168,168,306,PN_ALIGN_LEFT,false);
        }
        pn_frame_rect(frame,54,200,528,1,12);
        // 7 列整月月历网格 / 7-column full monthly calendar grid
        enum {CAL_X=56,CAL_W=75,CAL_CW=64,CAL_CH=38,CAL_Y0=248,CAL_RP=46};
        for(unsigned i=0;i<7u;i++)LTEXT(wdays[i],19,CAL_X+(int)i*CAL_W,232,CAL_CW,PN_ALIGN_CENTER,false);
        unsigned mdays=pn_bookmark_lock_month_days(year,month);
        unsigned first_wd=(weekday+7u-((day-1u)%7u))%7u;
        for(unsigned d=1u;d<=mdays && status==PN_OK;d++){
            unsigned slot=first_wd+(d-1u);
            unsigned row=slot/7u,col=slot%7u;
            if(row>=6u)break;
            int cx=CAL_X+(int)col*CAL_W,cy=CAL_Y0+(int)row*CAL_RP;
            bool is_today=(d==day);
            // 判断本周内是否有阅读记录用于柔和底色 / Highlight current week's reading days softly
            bool week_active=false;
            if(s->reading.dated && d<=day && (day-d)<=weekday){
                unsigned wd=weekday-(day-d);
                if(wd<7u && s->reading.week_ms[wd]>0)week_active=true;
            }
            if(is_today){
                pn_w_round_fill(frame,cx,cy,CAL_CW,CAL_CH,8,1);
            }else if(week_active){
                pn_w_round_fill(frame,cx,cy,CAL_CW,CAL_CH,8,12);
            }
            snprintf(line,sizeof line,"%u",d);
            status=pn_font_size(font,20);
            if(status==PN_OK)status=pn_w_text_ex(font,frame,line,cx,cy+27,CAL_CW,PN_ALIGN_CENTER,is_today?15:(d>day?8:0),is_today || week_active);
        }
    }else{
        LTEXT("日期待校时",36,54,164,528,PN_ALIGN_CENTER,true);
        LTEXT("联网校时后将自动展示完整当月阅读日历与黄历",21,54,224,528,PN_ALIGN_CENTER,false);
    }
    // 左下阅读节奏摘要带 / Bottom-left reading summary strip
    pn_frame_rect(frame,54,548,528,1,12);
    uint64_t week_ms=0;
    for(unsigned i=0;i<7u;i++)if(s->reading.dated)week_ms+=s->reading.week_ms[i];
    pn_w_round_fill(frame,54,564,254,64,12,14);pn_w_round_stroke(frame,54,564,254,64,12,1.0f,11);
    pn_w_round_fill(frame,328,564,254,64,12,14);pn_w_round_stroke(frame,328,564,254,64,12,1.0f,11);
    if(s->reading.known && s->reading.dated)snprintf(line,sizeof line,"今日 %llu 分 · %llu 翻页",(unsigned long long)(s->reading.today_ms/60000u),(unsigned long long)s->reading.today_turns);
    else snprintf(line,sizeof line,"今日阅读 —");
    LTEXT(line,19,64,604,234,PN_ALIGN_CENTER,true);
    if(s->reading.dated)snprintf(line,sizeof line,"本周累计 %llu 分钟",(unsigned long long)(week_ms/60000u));
    else snprintf(line,sizeof line,"本周累计 —");
    LTEXT(line,19,338,604,234,PN_ALIGN_CENTER,true);

    // ================= 右半区：邮戳顶栏 + 放大书封与进度 + 金句卡 + 本周趋势与黄历印记 =================
    // Right half: Postmark header + enlarged cover/progress + framed quote card + weekly trend & almanac seal
    LTEXT("READING POSTCARD",18,640,70,260,PN_ALIGN_LEFT,true);
    pn_w_ring(frame,1138.0f,65.0f,15.0f,1.5f,8);
    pn_w_ring(frame,1138.0f,65.0f,10.0f,1.0f,11);
    for(int w=0;w<3;w++)pn_frame_rect(frame,1076,58+w*6,38,1,10);
    pn_frame_rect(frame,640,84,518,1,12);

    const char *title=*s->book.title?s->book.title:"暂无阅读信息";
    if(cover)postcard_cover_blit(frame,cover,640,102,192,268);
    else{
        pn_w_round_fill(frame,640,102,192,268,8,14);pn_w_round_stroke(frame,640,102,192,268,8,1.5f,8);
        pn_w_icon(frame,PN_ICON_SHELF,704,204,64,6);
    }
    int tw=0,tsize=32;
    if(status==PN_OK){status=pn_font_size(font,tsize);if(status==PN_OK)status=pn_w_text_width_ex(font,title,true,&tw);}
    if(tw>304)tsize=26;
    bool two_line=tw>304;
    if(status==PN_OK){status=pn_font_size(font,tsize);if(status==PN_OK)status=pn_w_text_lines_ex(font,frame,title,854,136,304,2u,36,0,true);}
    snprintf(line,sizeof line,"作者 · %.120s",*s->book.author?s->book.author:"—");
    LTEXT(line,20,854,two_line?208:178,304,PN_ALIGN_LEFT,false);
    pn_w_book_percent(line,sizeof line,s->progress_known?s->basis:PN_RECENT_UNKNOWN_PROGRESS);
    LTEXT(line,46,854,268,150,PN_ALIGN_LEFT,true);
    if(s->count)snprintf(line,sizeof line,"第 %zu / %zu 章",s->section+1,s->count);else snprintf(line,sizeof line,"当前在读");
    LTEXT(line,19,1004,264,154,PN_ALIGN_RIGHT,false);
    pn_w_round_fill(frame,854,286,304,12,6,12);
    if(s->progress_known && s->basis)pn_w_round_fill(frame,854,286,(int)(304u*s->basis/10000u),12,6,1);
    char bhm[24];format_hm(bhm,sizeof bhm,s->reading.known?s->reading.total_ms:0u);
    if(s->reading.known)snprintf(line,sizeof line,"本书累计 %s · 翻页 %" PRIu64 " 次",bhm,s->reading.total_turns);
    else snprintf(line,sizeof line,"翻开书页，继续上次阅读");
    LTEXT(line,19,854,328,304,PN_ALIGN_LEFT,false);
    LTEXT("— " PN_BRAND_NAME " · 拾起上次的阅读",17,854,360,304,PN_ALIGN_LEFT,false);

    // 柔雾边框金句卡（自动单/双行垂直居中，消除多行空横线空洞）/ Soft framed quote card (centered 1-2 lines, no empty ruled void)
    pn_w_round_fill(frame,640,392,518,124,12,14);
    pn_w_round_stroke(frame,640,392,518,124,12,1.0f,11);
    pn_w_round_fill(frame,656,410,4,88,2,4);
    LTEXT("书摘 · 金句",18,674,422,180,PN_ALIGN_LEFT,true);
    const char *q=postcard_quote(s,year,month,day);
    if(status==PN_OK){
        unsigned qlines=1u;
        status=pn_font_size(font,24);
        if(status==PN_OK)(void)pn_w_text_lines_measure_ex(font,q,468,2u,false,&qlines);
        int qy=qlines>1u?460:478;
        if(status==PN_OK)status=pn_w_text_lines_ex(font,frame,q,674,qy,468,2u,34,1,false);
    }

    // 右下双卡：本周阅读趋势柱状图 + 黄历宜忌/藏书印记，底沿严格与左侧 y=628 齐平
    // Bottom-right dual cards: weekly reading bar chart + almanac/seal card, flush with left half bottom y=628
    pn_w_round_fill(frame,640,532,310,96,12,15);
    pn_w_round_stroke(frame,640,532,310,96,12,1.0f,11);
    uint64_t peak_ms=0;
    for(unsigned i=0;i<7u;i++)if(s->reading.dated && s->reading.week_ms[i]>peak_ms)peak_ms=s->reading.week_ms[i];
    LTEXT("本周趋势",16,654,554,100,PN_ALIGN_LEFT,true);
    if(s->reading.dated){
        unsigned avg_days=s->reading.weekday<7u?(s->reading.weekday+1u):7u;
        snprintf(line,sizeof line,"日均 %llu 分",(unsigned long long)(week_ms/60000u/avg_days));
    }else snprintf(line,sizeof line,"—");
    LTEXT(line,16,764,554,172,PN_ALIGN_RIGHT,false);
    pn_frame_rect(frame,654,602,282,1,12);
    for(unsigned i=0;i<7u && status==PN_OK;i++){
        int bx=660+(int)i*40;
        uint64_t ms=s->reading.dated?s->reading.week_ms[i]:0u;
        int bh=(peak_ms && ms)?(int)(ms*34u/peak_ms):0;
        if(ms && bh<4)bh=4;
        if(bh>0)pn_w_round_fill(frame,bx,602-bh,22,bh,4,(s->reading.dated && i==s->reading.weekday)?1:7);
        else pn_frame_rect(frame,bx+6,599,10,2,12);
        status=pn_font_size(font,14);
        if(status==PN_OK)status=pn_w_text_ex(font,frame,wdays[i],bx-4,620,30,PN_ALIGN_CENTER,(s->reading.dated && i==s->reading.weekday)?0:5,s->reading.dated && i==s->reading.weekday);
    }

    pn_w_round_fill(frame,964,532,194,96,12,14);
    pn_w_round_stroke(frame,964,532,194,96,12,1.0f,11);
    pn_chinese_calendar_t rcal;
    if(dated && pn_chinese_calendar_lookup(year,month,day,&rcal)==PN_OK){
        LTEXT(*rcal.ganzhi?rcal.ganzhi:rcal.lunar,16,976,556,170,PN_ALIGN_LEFT,true);
        pn_frame_rect(frame,976,564,170,1,12);
        if(status==PN_OK){
            status=pn_font_size(font,16);
            if(status==PN_OK)status=pn_w_text_lines_ex(font,frame,*rcal.yi?rcal.yi:"宜读书 · 静心阅读",976,588,170,2u,22,3,false);
        }
    }else{
        LTEXT("藏书印记",16,976,558,170,PN_ALIGN_CENTER,true);
        pn_frame_rect(frame,994,568,134,1,12);
        LTEXT("开卷有益",24,976,606,170,PN_ALIGN_CENTER,true);
    }
#undef LTEXT
    pn_status_t restored=pn_font_size(font,original);
    return status==PN_OK?restored:status;
}
pn_status_t pn_bookmark_lock_render(const pn_bookmark_lock_t *s,const pn_frame_t *cover,pn_font_t *font,const char *hint,pn_frame_t *frame){
    if(!s || !font || !font->impl || !hint || !frame || !frame->pixels ||
       s->basis>10000 || s->battery>100 || (s->count && s->section>=s->count) ||
       (cover && (!cover->pixels || cover->width!=PN_COVER_WIDTH || cover->height!=PN_COVER_HEIGHT || cover->stride!=PN_COVER_WIDTH/2)))return PN_INVALID;
    if(frame->width==1216 && frame->height==684 && frame->stride==608)return render_landscape_bookmark(s,cover,font,frame);
    if(frame->width!=684 || frame->height!=1216 || frame->stride!=342)return PN_INVALID;
    int original=font->pixels;pn_status_t status=pn_bookmark_art_draw(frame);char line[160];unsigned year=0,month=0,day=0,weekday=0;
    pn_frame_t default_cover;if(!cover && *s->book.title && pn_builtin_cover_frame(s->book.title,&default_cover)==PN_OK)cover=&default_cover;
    bool dated=s->date_known && pn_bookmark_lock_date(s->utc,&year,&month,&day,&weekday);
#define TEXT(value,size,x,y,width,align,bold) do {if(status==PN_OK)status=text(font,frame,value,size,x,y,width,align,bold);}while(0)
    if(cover)cover_paint(frame,cover);
    const char *title=*s->book.title?s->book.title:"暂无阅读信息";int width=0,title_size=72;
    if(status==PN_OK){status=pn_font_size(font,title_size);if(status==PN_OK)status=pn_w_text_width_ex(font,title,true,&width);}
    if(width>390)title_size=48;
    if(status==PN_OK){status=pn_font_size(font,title_size);if(status==PN_OK)status=pn_w_text_lines_ex(font,frame,title,26,title_size==72?221:190,392,2,63,0,true);}
    TEXT("作者",25,26,329,70,PN_ALIGN_LEFT,true);TEXT(*s->book.author?s->book.author:"—",25,105,329,292,PN_ALIGN_LEFT,false);
    if(dated)snprintf(line,sizeof line,"%04u.%02u.%02u  星期%s",year,month,day,((const char *const[]){"一","二","三","四","五","六","日"})[weekday]);else snprintf(line,sizeof line,"日期待校时");
    TEXT(line,22,26,383,235,PN_ALIGN_LEFT,false);
    if(s->battery>=0)snprintf(line,sizeof line,"电量 %d%%",s->battery);else snprintf(line,sizeof line,"电量 —");TEXT(line,21,267,383,133,PN_ALIGN_RIGHT,false);
    pn_w_book_percent(line,sizeof line,s->progress_known?s->basis:PN_RECENT_UNKNOWN_PROGRESS);
    TEXT(line,72,26,520,375,PN_ALIGN_LEFT,true);
    pn_w_round_fill(frame,27,526,381,14,6,12);
    if(s->progress_known && s->basis)pn_w_round_fill(frame,27,526,(int)(381u*s->basis/10000u),14,6,1);
    // 摘要仅显示章节、确认翻页和正文停留；不恢复全书页数或字数统计。 / Summary shows chapters, confirmed turns and body dwell only; no total-page or character statistics.
    if(s->count)snprintf(line,sizeof line,"%zu / %zu",s->section+1,s->count);else snprintf(line,sizeof line,"—");
    TEXT(line,25,91,655,181,PN_ALIGN_CENTER,true);
    TEXT("阅读位置",20,91,700,181,PN_ALIGN_CENTER,false);
    TEXT("翻页",21,314,651,65,PN_ALIGN_LEFT,false);
    if(s->reading.known && s->reading.dated)snprintf(line,sizeof line,"%" PRIu64 "次",s->reading.today_turns);else snprintf(line,sizeof line,"—次");TEXT(line,22,378,651,91,PN_ALIGN_RIGHT,true);
    TEXT("时长",21,314,698,65,PN_ALIGN_LEFT,false);
    if(s->reading.known && !s->reading.dated)snprintf(line,sizeof line,"待校时");else format_hm(line,sizeof line,s->reading.known?s->reading.today_ms:0);TEXT(line,22,378,698,91,PN_ALIGN_RIGHT,true);
    TEXT("翻页",21,516,651,48,PN_ALIGN_LEFT,false);
    if(s->reading.known)snprintf(line,sizeof line,"%" PRIu64 "次",s->reading.total_turns);else snprintf(line,sizeof line,"—次");TEXT(line,22,564,651,82,PN_ALIGN_RIGHT,true);
    TEXT("时长",21,516,698,48,PN_ALIGN_LEFT,false);format_hm(line,sizeof line,s->reading.known?s->reading.total_ms:0);TEXT(line,22,564,698,82,PN_ALIGN_RIGHT,true);
    uint64_t total=0,peak=0;
    for(unsigned i=0;i<7;i++){uint64_t ms=s->reading.dated?s->reading.week_ms[i]:0;if(UINT64_MAX-total<ms)total=UINT64_MAX;else total+=ms;if(ms>peak)peak=ms;}
    pn_frame_rect(frame,409,762,238,40,15);
    if(s->reading.dated)snprintf(line,sizeof line,"日均 %" PRIu64 "分 · 共 %" PRIu64 "分",total/60000u/(s->reading.weekday<7?s->reading.weekday+1u:7u),total/60000u);
    else snprintf(line,sizeof line,dated?"日均 0分 · 共 0分":"日期待校时");
    TEXT(line,18,409,790,236,PN_ALIGN_RIGHT,false);
    if(peak){uint64_t axis=peak/60000u+(peak%60000u!=0);snprintf(line,sizeof line,"%" PRIu64 "分",axis);TEXT(line,16,39,834,50,PN_ALIGN_LEFT,false);
        for(unsigned i=0;i<7;i++)if(s->reading.week_ms[i]){int height=(int)(s->reading.week_ms[i]/(long double)axis/60000u*103);if(height<1)height=1;pn_frame_rect(frame,86+(int)i*80,930-height,30,height,2);}}
    else TEXT(s->reading.dated || dated?"暂无阅读统计":"校时后记录每日统计",22,88,885,548,PN_ALIGN_CENTER,false);
    for(unsigned i=0;i<7;i++){pn_frame_rect(frame,84+(int)i*80,941,34,24,15);TEXT(((const char *const[]){"一","二","三","四","五","六","日"})[i],20,80+(int)i*80,960,42,PN_ALIGN_CENTER,false);}
    if(dated){pn_chinese_calendar_t calendar;pn_status_t loaded=pn_chinese_calendar_lookup(year,month,day,&calendar);
        if(loaded==PN_OK){
            snprintf(line,sizeof line,"%04u年%u月%u日",year,month,day);TEXT(line,18,92,1017,238,PN_ALIGN_CENTER,false);
            int size=53,lunar_width=0;
            if(status==PN_OK){do{status=pn_font_size(font,size);if(status==PN_OK)status=pn_w_text_width_ex(font,calendar.lunar,true,&lunar_width);if(status!=PN_OK || lunar_width<=238 || size<=30)break;size-=2;}while(true);}
            TEXT(calendar.lunar,size,91,1085,239,PN_ALIGN_CENTER,true);TEXT(calendar.ganzhi,16,90,1140,242,PN_ALIGN_CENTER,false);
            TEXT(*calendar.festival?calendar.festival:"—",18,471,1017,176,PN_ALIGN_LEFT,false);TEXT(calendar.term,18,471,1058,176,PN_ALIGN_LEFT,false);
            if(status==PN_OK){status=pn_font_size(font,17);if(status==PN_OK)status=pn_w_text_lines(font,frame,calendar.yi,471,1086,176,2,21,NULL);}
            if(status==PN_OK){status=pn_font_size(font,17);if(status==PN_OK)status=pn_w_text_lines(font,frame,calendar.ji,471,1130,176,2,21,NULL);}
        }else TEXT("暂无本地历表",25,91,1085,239,PN_ALIGN_CENTER,false);
    }else{TEXT("日期待校时",28,91,1085,239,PN_ALIGN_CENTER,true);TEXT("校时后显示黄历",19,471,1058,176,PN_ALIGN_LEFT,false);}
    // 旧调用参数保留兼容，锁屏不再叠加操作文字。/ Retain the legacy argument for compatibility without overlaying lock instructions.
    pn_status_t restored=pn_font_size(font,original);
#undef TEXT
    return status==PN_OK?restored:status;
}
