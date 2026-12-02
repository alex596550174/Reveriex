/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_workbench.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static void check_render(const pn_workbench_t *w,const pn_workbench_t *old,pn_font_t *font,
                         pn_frame_t *frame,pn_frame_t *expected,uint8_t *scratch,int regions){
    const size_t bytes=684u*1216u/2u;
    pn_wb_damage_t damage;
    assert(pn_wb_render_update(w,old,font,frame,scratch,&damage)==PN_OK);
    assert(regions<0?damage.full:(!damage.full && damage.count==(unsigned)regions));
    // 每个变化像素均须落在提交区域，且增量结果逐像素等于整绘。/ Every changed pixel must be covered and incremental output must equal a full repaint.
    if(!damage.full)for(int y=0;y<1216;y++)for(int x=0;x<684;x++){
        if(pn_frame_get(frame,x,y)==pn_frame_get(expected,x,y))continue;
        unsigned i=0;
        for(;i<damage.count;i++){
            pn_feedback_box_t b=damage.areas[i];
            if(x>=b.x && x<b.x+b.width && y>=b.y && y<b.y+b.height)break;
        }
        assert(i<damage.count);
    }
    assert(pn_wb_render(w,font,expected,scratch)==PN_OK);
    assert(!memcmp(frame->pixels,expected->pixels,bytes));
}

static void sample_page(char *line,unsigned page,unsigned total){
    size_t n=(size_t)snprintf(line,PN_WB_LINE,"PNW2 %u/%u",page+1,total);
    for(unsigned i=page*6;i<total && i<(page+1)*6;i++){
        n+=(size_t)snprintf(line+n,PN_WB_LINE-n,"\t%u|%08x|5|Project%u",i%4,i+1,i+1);
        assert(n<PN_WB_LINE);
    }
}

static void paging(pn_font_t *font,pn_frame_t *frame,pn_frame_t *expected,uint8_t *scratch){
    pn_workbench_t w={0},old;char wire[PN_WB_LINE];
    pn_wb_stream_t stream={0};const char *chosen;
    // 逐页到达时只提交完整批次，并优先找回换页的详情会话。/ Commit complete batches and follow a detail session that moved to a different page.
    assert(!pn_wb_collect(&stream,"PNW2 legacy",0,NULL));
    assert(!pn_wb_collect(&stream,"PNW1\t0|00000001|5|A",0,NULL));
    sample_page(wire,0,13);assert(!pn_wb_collect(&stream,wire,0,"0000000d"));
    sample_page(wire,1,13);assert(!pn_wb_collect(&stream,wire,0,"0000000d"));
    sample_page(wire,2,13);chosen=pn_wb_collect(&stream,wire,0,"0000000d");
    assert(chosen && !strncmp(chosen,"PNW2 3/13",9));
    sample_page(wire,0,13);assert(!pn_wb_collect(&stream,wire,0,NULL));
    sample_page(wire,2,13);assert(!pn_wb_collect(&stream,wire,0,NULL));
    assert(pn_wb_collect(&stream,"PNW1",0,NULL));
    sample_page(wire,0,4);assert(pn_wb_receive(&w,wire,0));
    check_render(&w,NULL,font,frame,expected,scratch,-1);
    // 五张保持上排两张的全部像素；六张改为两排三列。/ Five preserves both upper cards pixel for pixel; six uses two rows of three.
    const size_t bytes=684u*1216/2;uint8_t *four=malloc(bytes);assert(four);memcpy(four,frame->pixels,bytes);
    old=w;sample_page(wire,0,5);assert(pn_wb_receive(&w,wire,100));
    check_render(&w,&old,font,frame,expected,scratch,-1);
    for(int x=0;x<1216;x++)for(int y=56;y<314;y++){
        size_t byte=(size_t)(1215-x)*342+y/2;
        assert(four[byte]==frame->pixels[byte]);
    }
    free(four);
    assert(pn_wb_hit(&w,1160,185)==PN_WB_CARD+1 && pn_wb_hit(&w,1160,450)==PN_WB_CARD+4);
    old=w;sample_page(wire,0,6);assert(pn_wb_receive(&w,wire,200) && !w.turn_at);
    check_render(&w,&old,font,frame,expected,scratch,-1);
    assert(pn_wb_hit(&w,1160,185)==PN_WB_CARD+2 && pn_wb_hit(&w,1160,450)==PN_WB_CARD+5);
    old=w;sample_page(wire,0,10);assert(pn_wb_receive(&w,wire,300) && w.turn_at==6300);
    check_render(&w,&old,font,frame,expected,scratch,1);
    for(uint64_t t=1800;t<6300;t+=1500){assert(pn_wb_receive(&w,wire,t));assert(w.turn_at==6300);}
    old=w;pn_wb_tick(&w,6300);assert(w.wanted_page==1 && !w.turn_at);
    assert(!pn_wb_receive(&w,wire,6301));
    sample_page(wire,1,10);assert(pn_wb_receive(&w,wire,6400) && w.count==4 && w.page==1 && w.turn_at==12400);
    check_render(&w,&old,font,frame,expected,scratch,-1);
    assert(pn_wb_hit(&w,1160,185)==PN_WB_CARD+1 && pn_wb_hit(&w,1160,450)==PN_WB_CARD+3);
    pn_wb_command(&w,PN_WB_CARD+3,6500);assert(w.detail && !w.turn_at && !strcmp(w.slots[w.selected].id,"0000000a"));
    assert(pn_wb_receive(&w,wire,11500));pn_wb_tick(&w,13000);assert(w.page==1 && w.wanted_page==1 && w.detail);
    pn_wb_command(&w,PN_WB_NEXT,13200);sample_page(wire,0,10);
    assert(pn_wb_receive(&w,wire,13400) && w.detail && w.page==0 && w.selected==0);
    pn_wb_command(&w,PN_WB_OVERVIEW,13500);assert(w.turn_at==19500);
    pn_wb_tick(&w,19500);sample_page(wire,1,7);
    assert(pn_wb_receive(&w,wire,19550) && w.page==1 && w.count==1 && w.total==7);
    sample_page(wire,0,6);assert(pn_wb_receive(&w,wire,19800) && w.page==0 && w.wanted_page==0 && !w.turn_at);
    assert(!pn_wb_receive(&w,"PNW2 1/6\t0|00000001|5|Incomplete",19900) && w.seen==19800);
    assert(!pn_wb_receive(&w,"PNW2 2/6\t0|00000001|5|Bad",19900));
    assert(!pn_wb_receive(&w,"PNW2 1/999999999999999999\t0|00000001|5|Bad",19900));
    sample_page(wire,0,5);assert(pn_wb_receive(&w,wire,21500));pn_wb_tick(&w,24900);assert(!w.turn_at && w.wanted_page==0);
    sample_page(wire,0,7);assert(pn_wb_receive(&w,wire,25000) && w.turn_at==31000);
    pn_wb_tick(&w,33000);assert(!w.online && !w.turn_at && w.wanted_page==w.page);
}

static void rendering(void){
    pn_pool_t pool; assert(pn_pool_init(&pool,2u*1024u*1024u,NULL,NULL,NULL)==PN_OK);
    pn_font_t font={0};pn_text_source_t source=pn_font_builtin_source();
    assert(pn_font_open(&font,&pool,&source,24)==PN_OK);
    size_t bytes=684u*1216u/2u;
    uint8_t *a=malloc(bytes),*b=malloc(bytes),*scratch=malloc(PN_WB_SCRATCH);
    pn_frame_t frame,expected;assert(a && b && scratch);
    assert(pn_frame_bind(&frame,a,bytes,684,1216) && pn_frame_bind(&expected,b,bytes,684,1216));
    pn_workbench_t w={0},old;
    check_render(&w,NULL,&font,&frame,&expected,scratch,-1);
    old=w;const char *pair="PNW1\t0|00000001|1|Desk\t3|00000002|5|Book";
    assert(pn_wb_receive(&w,pair,0));check_render(&w,&old,&font,&frame,&expected,scratch,-1);
    old=w;pn_wb_tick(&w,1000);check_render(&w,&old,&font,&frame,&expected,scratch,2);
    old=w;w.dirty=false;
    assert(pn_wb_receive(&w,"PNW1\t0|00000001|8|Desk\t3|00000002|5|Book",1500) && !w.dirty);
    check_render(&w,&old,&font,&frame,&expected,scratch,0);
    old=w;assert(pn_wb_receive(&w,"PNW1\t0|00000001|4|Desk\t3|00000002|3|Book",2000));
    check_render(&w,&old,&font,&frame,&expected,scratch,4);
    old=w;pn_wb_tick(&w,3000);check_render(&w,&old,&font,&frame,&expected,scratch,2);
    old=w;pn_wb_tick(&w,10000);check_render(&w,&old,&font,&frame,&expected,scratch,1);
    old=w;pn_wb_command(&w,PN_WB_CARD,11000);check_render(&w,&old,&font,&frame,&expected,scratch,-1);
    old=w;assert(pn_wb_receive(&w,pair,12000));check_render(&w,&old,&font,&frame,&expected,scratch,4);
    old=w;pn_wb_command(&w,PN_WB_NEXT,12500);check_render(&w,&old,&font,&frame,&expected,scratch,1);
    old=w;assert(pn_wb_receive(&w,"PNW1",13000));check_render(&w,&old,&font,&frame,&expected,scratch,-1);
    old=w;assert(pn_wb_receive(&w,"PNW1\t0|00000001|7|A",13100));
    check_render(&w,&old,&font,&frame,&expected,scratch,-1);
    assert(pn_wb_hit(&w,1080,530)==PN_WB_CARD);
    old=w;assert(pn_wb_receive(&w,"PNW1\t0|00000001|7|A\t1|00000002|7|B",13200));
    check_render(&w,&old,&font,&frame,&expected,scratch,-1);
    assert(pn_wb_hit(&w,1080,530)==PN_WB_CARD+1 && pn_wb_hit(&w,605,100)<0);
    old=w;assert(pn_wb_receive(&w,"PNW1\t0|00000001|7|A\t1|00000002|7|B\t2|00000003|7|C",13300));
    check_render(&w,&old,&font,&frame,&expected,scratch,-1);
    assert(pn_wb_hit(&w,1080,530)<0 && pn_wb_hit(&w,115,530)==PN_WB_CARD+2);
    old=w;assert(pn_wb_receive(&w,"PNW1\t0|00000001|7|A\t1|00000002|7|B\t2|00000003|7|C\t3|00000004|7|D",13400));
    check_render(&w,&old,&font,&frame,&expected,scratch,1);
    // 读取固件绘出的像素，四个角色的八十帧互异且只有黑白。/ Check 80 distinct black-and-white frames through the shipped renderer.
    uint64_t fingerprints[80];unsigned used=0;
    assert(pn_wb_receive(&w,"PNW1\t0|00000001|0|A\t1|00000002|0|B\t2|00000003|0|C\t3|00000004|0|D",14000));
    for(unsigned state=0;state<10;state++)for(unsigned pose=0;pose<2;pose++){
        for(unsigned i=0;i<4;i++)w.slots[i].visible_state=(unsigned char)state;
        w.pose=pose!=0;w.pose_mask=15;
        assert(pn_wb_render(&w,&font,&frame,scratch)==PN_OK);
        for(unsigned i=0;i<4;i++){
            uint64_t hash=14695981039346656037ull;
            int left=35+(int)(i%2)*588,top=73+(int)(i/2)*276;
            for(int y=0;y<56;y++)for(int x=0;x<56;x++){
                uint8_t value=pn_frame_get(&frame,top+4*y,1215-left-4*x);
                assert(value==0 || value==15);hash=(hash^value)*1099511628211ull;
            }
            for(unsigned j=0;j<used;j++)assert(hash!=fingerprints[j]);
            fingerprints[used++]=hash;
        }
        old=w;old.pose=!w.pose;
        assert(pn_wb_render(&old,&font,&frame,scratch)==PN_OK);
        memcpy(expected.pixels,frame.pixels,bytes);
        check_render(&w,&old,&font,&frame,&expected,scratch,4);
    }
    paging(&font,&frame,&expected,scratch);
    free(a);free(b);free(scratch);pn_font_close(&font);assert(!pool.live);
}

static void loop_timing(void){
    const char *wire="PNW1\t3|00000001|5|Whale";
    pn_workbench_t w={0};
    assert(pn_wb_receive(&w,wire,100) && w.pose);
    for(unsigned i=0;i<5;i++){
        uint64_t start=100+3000*i;
        w.dirty=false;pn_wb_tick(&w,start+899);assert(w.pose && !w.dirty);
        pn_wb_tick(&w,start+900);assert(!w.pose && w.dirty);
        w.dirty=false;assert(pn_wb_receive(&w,wire,start+1550) && !w.dirty);
        pn_wb_tick(&w,start+2999);assert(!w.pose && !w.dirty);
        pn_wb_tick(&w,start+3000);assert(w.pose && w.dirty);
    }
    pn_wb_tick(&w,23000);assert(!w.online && !w.pose);
    w.dirty=false;pn_wb_tick(&w,26000);assert(!w.dirty && !w.pose);
    assert(pn_wb_receive(&w,wire,26100) && w.pose);
    assert(pn_wb_receive(&w,"PNW1",26300));w.dirty=false;
    pn_wb_tick(&w,30000);assert(!w.pose && !w.dirty);
    w=(pn_workbench_t){0};pn_wb_command(&w,PN_WB_DEMO,0);
    pn_wb_tick(&w,12950);assert(w.demo && !w.online && !w.pose);
    pn_wb_tick(&w,15000);assert(w.pose_mask==15);

    // 详情页中另一会话的独立节拍不得触发重绘。/ A hidden pet's independent clock must not request a detail redraw.
    w=(pn_workbench_t){0};
    assert(pn_wb_receive(&w,"PNW1\t0|00000001|5|A\t3|00000002|5|B",0));
    pn_wb_command(&w,PN_WB_CARD,0);pn_wb_tick(&w,900);w.dirty=false;
    assert(pn_wb_receive(&w,"PNW1\t0|00000001|5|A\t3|00000002|4|B",1800));
    assert(!w.dirty && w.pose_mask==2);
    pn_wb_tick(&w,2700);assert(!w.dirty && !w.pose);
    pn_wb_tick(&w,3000);assert(w.dirty && w.pose_mask==1);
}

int main(void){
    rendering();
    loop_timing();
    pn_workbench_t w={0};
    const char *pair="PNW1\t0|000000aa|4|项目\t0|000000bb|8|Reader";
    assert(pn_wb_receive(&w,pair,0) && w.online && w.count==2 && w.slots[0].state==4);
    pn_wb_command(&w,PN_WB_CARD+1,0);
    assert(w.detail && w.selected==1);
    pn_wb_tick(&w,1000); w.dirty=false;
    assert(pn_wb_receive(&w,pair,2000) && !w.dirty && !w.pose);
    assert(!pn_wb_receive(&w,"PNW1\t0|000000aa|4|ok\t0|000000aa|2|other",3000));
    assert(!pn_wb_receive(&w,"PNW1\t1|000000cc|1|\xc0\x80",3000));
    assert(!pn_wb_receive(&w,"PNW1\t0|000000bb|0|extra|bad",3000));
    assert(w.seen==2000 && !w.dirty && w.count==2 && w.selected==1);
    pn_wb_tick(&w,10000);
    assert(!w.online && w.slots[1].state==8 && w.detail);
    assert(pn_wb_receive(&w,"PNW1\t0|000000bb|5|Reader",10001));
    assert(w.selected==0 && w.detail && w.online);
    assert(pn_wb_receive(&w,"PNW1",10002) && !w.count && !w.detail);
    pn_wb_tick(&w,20000);pn_wb_command(&w,PN_WB_DEMO,20001);
    assert(w.count==4 && w.demo && !w.online);
    assert(pn_wb_hit(&w,41,109)==PN_WB_CARD && pn_wb_hit(&w,605,112)==-1);
    pn_wb_command(&w,PN_WB_DEMO,20100);assert(w.slots[0].state==3);
    assert(pn_wb_receive(&w,pair,20200) && !w.demo && w.count==2);
    const char *edit="PNW1\t0|000000aa|4|项目\t0|000000bb|2|Reader";
    assert(pn_wb_receive(&w,edit,20500) && w.slots[1].visible_state==8);
    pn_wb_tick(&w,23499);assert(w.slots[1].visible_state==8);
    pn_wb_tick(&w,23500);assert(w.slots[1].visible_state==2 && w.pose);
    assert(pn_wb_receive(&w,edit,23510) && w.pose_mask==3);
    assert(pn_wb_receive(&w,"PNW1\t0|000000aa|5|项目\t0|000000bb|2|Reader",23750) && w.pose_mask==3);
    pn_wb_tick(&w,24400);assert(w.pose_mask==1);
    pn_wb_tick(&w,24650);assert(!w.pose);
    return 0;
}
