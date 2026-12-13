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
/// 双线性采样绘制横屏画册书封（含纸张投影、书脊压痕与侧边页厚层次，零新增位图）。
/// Bilinearly sample and frame the landscape editorial book cover (layered drop shadow, spine crease, and page-edge thickness; zero extra bitmaps).
static void folio_cover_blit(pn_frame_t *frame,const pn_frame_t *cover,int x,int y,int w,int h){
    if(!frame || !cover || !cover->pixels || cover->width<1 || cover->height<1 || w<8 || h<8)return;
    // 柔和双层纸面投影 + 右/底页厚书页 / Soft layered paper shadow + right/bottom book-leaf thickness
    pn_w_round_fill(frame,x+8,y+10,w+4,h+2,6,13);
    pn_w_round_fill(frame,x+4,y+6,w+4,h+2,5,12);
    pn_frame_rect(frame,x+w,y+3,6,h-2,15);
    pn_frame_rect(frame,x+w+2,y+5,1,h-6,11);
    pn_frame_rect(frame,x+w+4,y+6,1,h-8,10);
    pn_frame_rect(frame,x+w+5,y+3,1,h-2,7);
    pn_frame_rect(frame,x+3,y+h,w+3,5,15);
    pn_frame_rect(frame,x+5,y+h+2,w-1,1,11);
    pn_frame_rect(frame,x+3,y+h+4,w+3,1,7);
    for(int dy=0;dy<h;dy++){
        float sy=(h>1)?((float)dy*(float)(cover->height-1)/(float)(h-1)):0.0f;
        int iy=(int)sy,ny=iy+1<cover->height?iy+1:iy;
        float fy=sy-(float)iy;
        for(int dx=0;dx<w;dx++){
            float sx=(w>1)?((float)dx*(float)(cover->width-1)/(float)(w-1)):0.0f;
            int ix=(int)sx,nx=ix+1<cover->width?ix+1:ix;
            float fx=sx-(float)ix;
            float top=pn_frame_get(cover,ix,iy)*(1.0f-fx)+pn_frame_get(cover,nx,iy)*fx;
            float bot=pn_frame_get(cover,ix,ny)*(1.0f-fx)+pn_frame_get(cover,nx,ny)*fx;
            uint8_t shade=(uint8_t)(top*(1.0f-fy)+bot*fy+0.5f);
            // 左侧细微书脊压痕与高光 / Subtle hardcover spine crease and highlight on left edge
            if(dx<3)shade=shade>4u?(uint8_t)(shade-4u):0u;
            else if(dx==4 && shade<14u)shade=(uint8_t)(shade+1u);
            pn_frame_pixel(frame,x+dx,y+dy,shade);
        }
    }
    pn_w_outline(frame,x,y,w,h,1,3);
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
/// 提取空格前首段短词（如节气名或干支年），防止印章/副标题出现省略号截断。
/// Extract the first space-delimited token (e.g. solar term or year stem-branch) to avoid ellipsis truncation.
static void first_token(const char *src,char *dst,size_t cap,const char *fallback){
    if(!dst || !cap)return;
    if(!src || !*src){snprintf(dst,cap,"%s",fallback?fallback:"");return;}
    size_t k=0;
    while(src[k] && src[k]!=' ' && k+1u<cap){dst[k]=src[k];k++;}
    dst[k]=0;
    if(!dst[0] && fallback)snprintf(dst,cap,"%s",fallback);
}
/// 横屏本地书签锁屏：杂志画册双页展陈版式（左柔雾展台书封+书名进度 / 右纯白日历+本周节奏+文学金句）。
/// Landscape local bookmark lockscreen: editorial artbook spread (left mist folio cover/progress + right crisp calendar/rhythm/quote).
static pn_status_t render_landscape_bookmark(const pn_bookmark_lock_t *s,const pn_frame_t *cover,pn_font_t *font,pn_frame_t *frame){
    int original=font->pixels;pn_status_t status=PN_OK;char line[160];unsigned year=0,month=0,day=0,weekday=0;
    pn_frame_clear(frame,15);
    pn_frame_t default_cover;if(!cover && *s->book.title && pn_builtin_cover_frame(s->book.title,&default_cover)==PN_OK)cover=&default_cover;
    bool dated=s->date_known && pn_bookmark_lock_date(s->utc,&year,&month,&day,&weekday);
    static const char *const wdays[7]={"一","二","三","四","五","六","日"};
    uint64_t week_ms=0;
    for(unsigned i=0;i<7u;i++)if(s->reading.dated)week_ms+=s->reading.week_ms[i];
#define LTEXT_C(value,size,x,y,width,align,ink,bold) do {if(status==PN_OK){status=pn_font_size(font,size);if(status==PN_OK)status=pn_w_text_ex(font,frame,value,x,y,width,align,ink,bold);}}while(0)

    // ================= 左页展台（0..468）：柔雾纸底 + 精装书封 + 书名作者 + 极简进度 =================
    // Left Exhibition Folio (0..468): soft warm-gray paper + hardcover book + title/author + refined progress
    pn_frame_rect(frame,0,0,468,684,14);
    pn_frame_rect(frame,468,0,1,684,11);
    LTEXT_C(PN_BRAND_NAME,18,40,48,180,PN_ALIGN_LEFT,3,true);
    if(s->count)snprintf(line,sizeof line,"第 %zu / %zu 章",s->section+1,s->count);
    else snprintf(line,sizeof line,"在读书签");
    LTEXT_C(line,17,220,48,208,PN_ALIGN_RIGHT,6,false);
    pn_frame_rect(frame,40,62,388,1,12);

    // 居中精装书封（216×300，标准书封比例 0.72）/ Centered hardcover book cover (216x300, 0.72 aspect)
    const char *title=*s->book.title?s->book.title:"暂无阅读信息";
    if(cover)folio_cover_blit(frame,cover,126,84,216,300);
    else{
        pn_w_round_fill(frame,130,90,216,300,8,12);
        pn_w_round_fill(frame,126,84,216,300,8,15);
        pn_w_round_stroke(frame,126,84,216,300,8,1.5f,6);
        pn_w_icon(frame,PN_ICON_SHELF,202,202,64,6);
    }

    // 居中展陈书名与作者 / Centered monograph title & author placard
    int tw=0,tsize=28;
    if(status==PN_OK){status=pn_font_size(font,tsize);if(status==PN_OK)status=pn_w_text_width_ex(font,title,true,&tw);}
    if(tw>368)tsize=24;
    unsigned tlines=1u;
    if(status==PN_OK){status=pn_font_size(font,tsize);if(status==PN_OK)(void)pn_w_text_lines_measure_ex(font,title,380,2u,true,&tlines);}
    if(status==PN_OK){
        int ty=tlines>1u?426:438;
        status=pn_w_text_lines_centered_ex(font,frame,title,44,ty,380,2u,32,0,true,NULL);
    }
    const char *author_str=*s->book.author?s->book.author:"本地藏书";
    LTEXT_C(author_str,18,44,tlines>1u?492:474,380,PN_ALIGN_CENTER,5,false);

    // 极简进度与阅读汇总 / Minimalist progress bar & dwell footer
    pn_frame_rect(frame,56,512,356,1,12);
    pn_w_book_percent(line,sizeof line,s->progress_known?s->basis:PN_RECENT_UNKNOWN_PROGRESS);
    LTEXT_C(line,38,48,564,164,PN_ALIGN_LEFT,0,true);
    if(s->reading.known){
        char bhm[24];format_hm(bhm,sizeof bhm,s->reading.total_ms);
        snprintf(line,sizeof line,"累计 %s · %" PRIu64 " 翻页",bhm,s->reading.total_turns);
    }else snprintf(line,sizeof line,"拾起上次的阅读");
    LTEXT_C(line,16,204,558,216,PN_ALIGN_RIGHT,5,false);
    pn_w_round_fill(frame,48,582,372,6,3,12);
    int pfill=(s->progress_known && s->basis)?(int)(372u*s->basis/10000u):0;
    if(pfill>0)pn_w_round_fill(frame,48,582,pfill,6,3,1);
    if(s->progress_known)pn_w_dot(frame,(float)(48+pfill),585.0f,5.5f,1);
    pn_frame_rect(frame,48,608,372,1,13);
    if(s->reading.known && s->reading.dated)snprintf(line,sizeof line,"今日 %llu 分 · %llu 翻页",(unsigned long long)(s->reading.today_ms/60000u),(unsigned long long)s->reading.today_turns);
    else snprintf(line,sizeof line,"今日阅读 —");
    LTEXT_C(line,16,48,636,216,PN_ALIGN_LEFT,4,false);
    if(s->progress_known){
        // 与上方显示的已读百分比同精度取补，确保“已读 + 余量 = 100.0%”。
        // Complement the displayed tenths-of-a-percent progress so read + remaining always equals 100.0%.
        unsigned shown=(s->basis<=10000u?s->basis:10000u)/10u;
        unsigned rem=1000u-shown;
        snprintf(line,sizeof line,"余 %u.%u%%",rem/10u,rem%10u);
    }else snprintf(line,sizeof line,"书签待续");
    LTEXT_C(line,16,264,636,156,PN_ALIGN_RIGHT,4,false);

    // ================= 右页编排（469..1216）：藏书票页眉 + 大号日期印章 + 月历与阅读节奏 + 金句 =================
    // Right Editorial Folio (469..1216): Ex Libris header + Hero date/stamp + Calendar & Rhythm + Literary Quote
    LTEXT_C("EX LIBRIS · 藏书书签",17,512,48,320,PN_ALIGN_LEFT,5,true);
    if(s->battery>=0){
        snprintf(line,sizeof line,"%d%%",s->battery);
        LTEXT_C(line,17,1040,48,90,PN_ALIGN_RIGHT,4,false);
        pn_w_battery_status(frame,1138,32,34,18,s->battery,false,3);
    }else LTEXT_C("电量 —",17,1040,48,132,PN_ALIGN_RIGHT,6,false);
    pn_frame_rect(frame,512,62,660,1,12);

    if(dated){
        snprintf(line,sizeof line,"%02u",day);
        LTEXT_C(line,92,512,186,136,PN_ALIGN_LEFT,0,true);
        snprintf(line,sizeof line,"%04u 年 %u 月",year,month);
        LTEXT_C(line,26,656,120,348,PN_ALIGN_LEFT,0,true);
        pn_chinese_calendar_t cal;
        if(pn_chinese_calendar_lookup(year,month,day,&cal)==PN_OK){
            char gy[32]="",sterm[32]="";
            first_token(cal.ganzhi,gy,sizeof gy,"");
            first_token(*cal.festival?cal.festival:cal.term,sterm,sizeof sterm,"宜读书");
            if(*gy)snprintf(line,sizeof line,"星期%s · %s",wdays[weekday],gy);
            else snprintf(line,sizeof line,"星期%s · 阅读日历",wdays[weekday]);
            LTEXT_C(line,21,656,156,348,PN_ALIGN_LEFT,3,false);
            if(*cal.term)snprintf(line,sizeof line,"%.64s",cal.term);
            else snprintf(line,sizeof line,"静心阅读 · 本地书签日历");
            LTEXT_C(line,17,656,188,348,PN_ALIGN_LEFT,6,false);
            // 建筑感节气农历印章卡（反白黑顶栏 + 农历大字 + 宜静读，绝无截断与重复）
            // Architectural solar-term & lunar stamp (dark top band + bold lunar date + clean motto, zero truncation/duplication)
            pn_w_round_stroke(frame,1020,88,152,108,10,1.5f,3);
            pn_w_round_fill(frame,1020,88,152,32,10,2);
            pn_frame_rect(frame,1020,108,152,12,2);
            LTEXT_C(sterm,16,1024,111,144,PN_ALIGN_CENTER,15,true);
            LTEXT_C(cal.lunar,23,1024,154,144,PN_ALIGN_CENTER,0,true);
            LTEXT_C("宜 · 静心阅读",15,1024,182,144,PN_ALIGN_CENTER,6,false);
        }else{
            snprintf(line,sizeof line,"星期%s · 阅读日历",wdays[weekday]);
            LTEXT_C(line,21,656,156,348,PN_ALIGN_LEFT,3,false);
            LTEXT_C("拾起上次的阅读",17,656,188,348,PN_ALIGN_LEFT,6,false);
        }
    }else{
        LTEXT_C("日期待校时",34,512,144,660,PN_ALIGN_LEFT,0,true);
        LTEXT_C("联网校时后自动呈现完整当月阅读日历与农历节气",19,512,184,660,PN_ALIGN_LEFT,6,false);
    }
    pn_frame_rect(frame,512,222,660,1,12);

    // 中部双栏编排：左紧凑月历（5/6行自动居中） + 右本周 7 日阅读趋势柱图
    // Middle dual split: left compact monthly calendar (auto-centered 5/6 rows) + right 7-day reading bar chart
    if(dated){
        enum {CAL_X=512,CAL_PITCH=56,CAL_CW=46,CAL_CH=30};
        for(unsigned i=0;i<7u;i++)LTEXT_C(wdays[i],16,CAL_X+(int)i*CAL_PITCH,260,CAL_PITCH,PN_ALIGN_CENTER,i>=5u?7:5,false);
        unsigned mdays=pn_bookmark_lock_month_days(year,month);
        unsigned first_wd=(weekday+7u-((day-1u)%7u))%7u;
        unsigned total_rows=(first_wd+mdays+6u)/7u;if(total_rows>6u)total_rows=6u;
        int row_pitch=(total_rows<=5u)?40:35;
        int cal_y0=276+(total_rows<=5u?10:2);
        for(unsigned d=1u;d<=mdays && status==PN_OK;d++){
            unsigned slot=first_wd+(d-1u);
            unsigned row=slot/7u,col=slot%7u;
            if(row>=6u)break;
            int px=CAL_X+(int)col*CAL_PITCH+(CAL_PITCH-CAL_CW)/2;
            int cy=cal_y0+(int)row*row_pitch;
            bool is_today=(d==day);
            bool week_active=false;
            if(s->reading.dated && d<=day && (day-d)<=weekday){
                unsigned wd=weekday-(day-d);
                if(wd<7u && s->reading.week_ms[wd]>0)week_active=true;
            }
            if(is_today){
                pn_w_round_fill(frame,px,cy-2,CAL_CW,CAL_CH+4,8,1);
            }else if(week_active){
                pn_w_round_fill(frame,px,cy-2,CAL_CW,CAL_CH+4,8,13);
                pn_w_dot(frame,(float)(px+CAL_CW/2),(float)(cy+CAL_CH-2),1.8f,4);
            }
            snprintf(line,sizeof line,"%u",d);
            LTEXT_C(line,18,px,cy+(week_active && !is_today?19:21),CAL_CW,PN_ALIGN_CENTER,is_today?15:(d>day?8:2),is_today || week_active);
        }
    }else{
        LTEXT_C("本月阅读日历",22,512,350,392,PN_ALIGN_CENTER,5,true);
        LTEXT_C("校时后自动点亮每日阅读足迹",17,512,386,392,PN_ALIGN_CENTER,7,false);
    }

    // 中缝竖线 / Hairline column rule
    pn_frame_rect(frame,924,244,1,254,13);

    // 右栏：本周阅读 7 日柱状图 / Right sub-column: 7-day reading rhythm chart
    uint64_t peak_ms=0;
    for(unsigned i=0;i<7u;i++)if(s->reading.dated && s->reading.week_ms[i]>peak_ms)peak_ms=s->reading.week_ms[i];
    LTEXT_C("本周阅读",17,944,260,108,PN_ALIGN_LEFT,1,true);
    if(s->reading.dated){
        unsigned avg_days=s->reading.weekday<7u?(s->reading.weekday+1u):7u;
        snprintf(line,sizeof line,"日均 %llu 分",(unsigned long long)(week_ms/60000u/avg_days));
    }else snprintf(line,sizeof line,"日均 —");
    LTEXT_C(line,15,1052,260,120,PN_ALIGN_RIGHT,6,false);
    // 虚线参考线（100% / 50%）与底轴 / Subtle dotted reference lines (100%/50%) and baseline
    for(int dx=944;dx<1172;dx+=8){pn_frame_rect(frame,dx,304,3,1,13);pn_frame_rect(frame,dx,364,3,1,13);}
    pn_frame_rect(frame,944,424,228,1,10);
    for(unsigned i=0;i<7u && status==PN_OK;i++){
        int bx=950+(int)i*32;
        uint64_t ms=s->reading.dated?s->reading.week_ms[i]:0u;
        int bh=(peak_ms && ms)?(int)(ms*114u/peak_ms):0;
        if(ms && bh<5)bh=5;
        bool cur_wd=s->reading.dated && i==s->reading.weekday;
        if(bh>0)pn_w_round_fill(frame,bx,424-bh,16,bh,4,cur_wd?1:7);
        else pn_frame_rect(frame,bx+3,421,10,2,12);
        LTEXT_C(wdays[i],14,bx-5,444,26,PN_ALIGN_CENTER,cur_wd?0:6,cur_wd);
    }
    pn_frame_rect(frame,944,462,228,1,13);
    LTEXT_C("本周累计",16,944,492,96,PN_ALIGN_LEFT,6,false);
    if(s->reading.dated)snprintf(line,sizeof line,"%llu 分钟",(unsigned long long)(week_ms/60000u));
    else snprintf(line,sizeof line,"—");
    LTEXT_C(line,19,1040,492,132,PN_ALIGN_RIGHT,0,true);

    // 底部文学金句展带（柔雾纸卡 + 墨色竖标 + 引号水印 + 居中金句）/ Bottom literary quote band
    pn_w_round_fill(frame,512,524,660,122,12,14);
    pn_w_round_stroke(frame,512,524,660,122,12,1.0f,12);
    pn_w_round_fill(frame,528,544,3,82,2,3);
    LTEXT_C("“",38,542,576,34,PN_ALIGN_LEFT,9,true);
    const char *q=postcard_quote(s,year,month,day);
    if(status==PN_OK){
        unsigned qlines=1u;
        int qpx=22,qw=580;
        status=pn_font_size(font,qpx);
        if(status==PN_OK){
            int full_w=0;(void)pn_w_text_width_ex(font,q,false,&full_w);
            if(full_w>qw && full_w<=qw+64){qpx=20;status=pn_font_size(font,qpx);}
        }
        if(status==PN_OK)(void)pn_w_text_lines_measure_ex(font,q,qw,2u,false,&qlines);
        int qy=qlines>1u?566:586;
        if(status==PN_OK)status=pn_w_text_lines_ex(font,frame,q,572,qy,qw,2u,30,1,false);
    }
    LTEXT_C("— 书香致远 · " PN_BRAND_NAME,15,578,632,572,PN_ALIGN_RIGHT,6,false);
#undef LTEXT_C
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
