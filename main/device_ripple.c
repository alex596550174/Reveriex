/* SPDX-License-Identifier: Apache-2.0
 * 中文：每拍为8个弧形等级各构一张原GC16相位LUT，查表时按输入行指针确定物理行、按段选表；未起步/已完成的等级输出保持。
 * English: each tick builds one original GC16 phase LUT per arc level; lookup derives the physical row from the input pointer and picks a table per run, with not-yet-started or finished levels holding. */
#include "device_ripple.h"
#include "pn_brand.h"
#include "pn_orientation.h"
#include <string.h>
#if defined(ESP_PLATFORM)
#include "esp_attr.h"
#else
#define IRAM_ATTR
#endif
#if defined(ESP_PLATFORM)
#include "esp_attr.h"
#define PN_EXT_BSS EXT_RAM_BSS_ATTR ///< 大静态表放PSRAM，片内留给无线与任务栈 / Large static tables live in PSRAM, leaving internal RAM for radio and task stacks
#else
#define PN_EXT_BSS
#endif

static struct {
    bool armed,selected,invalid,changed_only,flat,white_push;int mode;
    const EpdWaveformPhases *source;
    const pn_ripple_row_t *rows;
    uint32_t (*tables)[256];
    const uint8_t *difference;
    pn_ripple_build_fn build;
    pn_ripple_lookup_fn lookup;
} active;
static uint8_t carrier_luts[PN_DEVICE_RIPPLE_MAX_PHASES+(PN_RIPPLE_BANDS-1)*PN_DEVICE_RIPPLE_STEP][16][4] PN_EXT_BSS;
static EpdWaveformPhases carrier;
static const EpdWaveformPhases *carrier_ranges[1];
static EpdWaveformMode carrier_mode;
static const EpdWaveformMode *carrier_modes[1];
static EpdWaveform carrier_wave;
/// 残影账本：每像素1bit，按差分缓冲物理布局（行×列）。/ Ghost ledger: one bit per pixel in the difference buffer's physical layout (rows × columns).
static uint8_t ghost[PN_RIPPLE_ROWS*PN_RIPPLE_COLUMNS/8] PN_EXT_BSS;
static bool ghost_all=true; ///< 账本不完整：下一次清理驱动整页 / Ledger incomplete: the next clean drives the whole page

enum { GC16_TYPE=2, GL16_TYPE=5, PACKING_1PPB_DIFFERENCE=0x100 };

int pn_device_ripple_ticks(void){return carrier.phases;}
void pn_device_ripple_ghost_forget(void){ghost_all=true;}
void pn_device_ripple_ghost_clear(void){memset(ghost,0,sizeof ghost);ghost_all=false;}
bool pn_device_ripple_ghost_selective(void){return !ghost_all;}
void pn_device_ripple_ghost_note(const uint8_t *target,const uint8_t *shown){
    if(ghost_all || !target || !shown)return;
    // 4bpp帧每字节两像素且行宽恰为1216/2，故像素序号=2×字节偏移；每32位字8像素正好对应账本1字节。
    // 4bpp frames hold two pixels per byte with rows exactly 1216/2 bytes, so pixel index = 2 x byte offset; each 32-bit word's 8 pixels map to exactly one ledger byte.
    for(size_t k=0;k<sizeof ghost;k++){
        uint32_t a,b;memcpy(&a,target+4*k,4);memcpy(&b,shown+4*k,4);uint32_t x=a^b;if(!x)continue;
        x|=x>>1;x|=x>>2;x&=0x11111111u;uint8_t bits=0;for(unsigned i=0;i<8;i++)bits|=(uint8_t)(((x>>(4*i))&1u)<<i);ghost[k]|=bits;
    }
}
/// 四字节内各像素(to<<4|from)是否同色：同色字节结果为0。/ Same-color test for four (to<<4|from) bytes: a same-color byte yields zero.
static inline uint32_t changed_bytes(uint32_t w){return ((w>>4)^w)&0x0F0F0F0Fu;}
/// 差分就绪后、首拍前执行一次：柔和波纹把变化像素记入账本；选择性清理把账上同色像素改成from相差一级的迁移，
/// 使其仍按原GC16完整清理并落到同一目标灰度，而账外同色像素命中清零的同色项保持不动。
/// Run once after the difference is ready and before the first tick: gentle ripples record changed pixels; a selective clean rewrites ledger same-color pixels into a transition whose from differs by one level,
/// so they still run the complete original GC16 and land on the same target gray, while off-ledger same-color pixels hit the zeroed same-color entries and hold.
static void ghost_prepare(uint8_t *difference){
    if(ghost_all)return;
    uint32_t *words=(uint32_t *)difference;
    for(size_t i=0;i<(size_t)PN_RIPPLE_ROWS*PN_RIPPLE_COLUMNS/4u;i++){
        uint32_t w=words[i],changed=changed_bytes(w);uint8_t *bits=&ghost[i/2u];unsigned shift=(unsigned)(i&1u)*4u;
        if(active.mode==GL16_TYPE){
            // 白推：账上且保持纯白(0xFF)的像素改为0→15迁移——原GL16该项只有约18个白相、没有黑相，推掉浅灰残影而不闪黑；推后出账。
            // White push: ledger pixels staying pure white (0xFF) become the 0->15 transition, whose original GL16 entry is about 18 white phases with no black phase, removing light-gray ghosts without a dark flash; pushed pixels leave the ledger.
            if(active.white_push){unsigned marks=(*bits>>shift)&15u;
                if(marks){for(unsigned j=0;j<4;j++)if((marks&(1u<<j)) && ((w>>(8*j))&0xFFu)==0xFFu){w&=~(0x0Fu<<(8*j));*bits&=(uint8_t)~(1u<<(shift+j));}words[i]=w;}}
            if(!changed)continue;
            for(unsigned j=0;j<4;j++)if(changed&(0xFFu<<(8*j)))*bits|=(uint8_t)(1u<<(shift+j));
        }else{
            unsigned marks=(*bits>>shift)&15u;if(!marks)continue;
            for(unsigned j=0;j<4;j++)if((marks&(1u<<j)) && !(changed&(0xFFu<<(8*j))))w^=1u<<(8*j);
            words[i]=w;
        }
    }
}

/// 每拍为各等级构表；前导保持判断仍读载体中原样复制的前P相。/ Build one table per level per tick; leading-hold detection still reads the first P phases copied verbatim into the carrier.
static void ripple_build(uint8_t *lut,const EpdWaveformPhases *phases,int frame){
    (void)lut;(void)phases;
    for(int b=0;b<(active.flat?1:PN_RIPPLE_BANDS);b++){
        int phase=frame-b*PN_DEVICE_RIPPLE_STEP;
        if(phase>=0 && phase<active.source->phases)active.build((uint8_t *)active.tables[b],active.source,phase);
        else memset(active.tables[b],0,sizeof active.tables[b]);
        // 柔和波纹不驱动颜色未变的像素（差分索引to==from），只有变化的文字随波前替换。/ Gentle ripples never drive unchanged pixels (difference index to==from); only changed text follows the wavefront.
        if(active.changed_only)for(unsigned v=0;v<16;v++)active.tables[b][v<<4|v]=0;
    }
}
/// 四像素一组跨段时逐像素选表，组内像素顺序同原查表（低位在左）。/ A four-pixel group crossing runs selects per pixel, in the original order (low bits first).
static inline uint8_t IRAM_ATTR mixed_group(const pn_ripple_row_t *row,unsigned segment,const uint8_t *bytes,unsigned x){
    uint8_t packed=0;
    for(unsigned j=0;j<4;j++){while(row->end[segment]<=x+j)segment++;packed|=(uint8_t)(active.tables[row->band[segment]][bytes[x+j]]<<(2*j));}
    return packed;
}
static void IRAM_ATTR ripple_lookup(const uint32_t *line,uint8_t *out,const uint8_t *lut,uint32_t width){
    (void)lut;
    uintptr_t at=(uintptr_t)line,base=(uintptr_t)active.difference;
    // 只接受冻结的完整差分布局；行号来自指针，禁止用调用次数推测。/ Accept only the frozen full difference layout; the row comes from the pointer, never a call count.
    if(width!=PN_RIPPLE_COLUMNS || at<base || at-base>=(uintptr_t)PN_RIPPLE_ROWS*PN_RIPPLE_COLUMNS || (at-base)%PN_RIPPLE_COLUMNS){active.invalid=true;memset(out,0,width/4);return;}
    // 平铺（菜单维护）不错峰：整行一张表，交给原查表。/ Flat (menu maintenance) has no stagger: one table per line through the original lookup.
    if(active.flat){active.lookup(line,out,(const uint8_t *)active.tables[0],width);return;}
    const pn_ripple_row_t *row=&active.rows[(at-base)/PN_RIPPLE_COLUMNS];const uint8_t *bytes=(const uint8_t *)line;
    unsigned x=0,segment=0;
    while(x<PN_RIPPLE_COLUMNS){
        while(row->end[segment]<=x)segment++;
        unsigned stop=row->end[segment]&~3u;
        if(stop>x){
            const uint32_t *table=active.tables[row->band[segment]];unsigned n=stop-x;
            // 足够长的段交给原查表（含S3向量路径），短段逐组查同一张表。/ Long runs go to the original lookup (including the S3 vector path); short runs look up the same table group by group.
            if(n>=32)active.lookup((const uint32_t *)(bytes+x),out+x/4,(const uint8_t *)table,n);
            else for(unsigned g=x;g<stop;g+=4)out[g/4]=(uint8_t)(table[bytes[g]]|(table[bytes[g+1]]<<2)|(table[bytes[g+2]]<<4)|(table[bytes[g+3]]<<6));
            x=stop;continue;
        }
        out[x/4]=mixed_group(row,segment,bytes,x);x+=4;
    }
}
bool pn_device_ripple_begin(pn_device_ripple_memory_t *memory,const EpdWaveform *original,int mode,bool reverse,const uint8_t *difference,const EpdWaveform **waveform){
    return pn_device_ripple_begin_ex(memory,original,mode,reverse,false,false,difference,waveform);
}
bool pn_device_ripple_begin_ex(pn_device_ripple_memory_t *memory,const EpdWaveform *original,int mode,bool reverse,bool flat,bool white_push,const uint8_t *difference,const EpdWaveform **waveform){
    if((white_push && (mode!=GL16_TYPE || ghost_all)))return false;
    if(active.armed || !memory || !memory->tables || !original || !difference || !waveform || ((uintptr_t)difference&15u) || original->num_temp_ranges!=1 || !original->mode_data || (mode!=GC16_TYPE && mode!=GL16_TYPE))return false;
    const EpdWaveformPhases *source=NULL;
    for(int i=0;i<original->num_modes;i++)if(original->mode_data[i] && original->mode_data[i]->type==mode && original->mode_data[i]->temp_ranges==1)source=original->mode_data[i]->range_data[0];
    // 逐相变时会让同拍不同等级要求不同时长，拒绝。/ Per-phase timing would demand different durations for levels sharing a tick, so refuse.
    if(!source || !source->luts || source->phase_times || source->phases<1 || source->phases>PN_DEVICE_RIPPLE_MAX_PHASES)return false;
    int direction=reverse?1:0;
    if(!flat){
        if(!memory->rows[direction])return false;
        if(!memory->rows_ready[direction]){if(pn_ripple_rows(reverse,memory->rows[direction],PN_RIPPLE_ROWS)!=PN_OK)return false;memory->rows_ready[direction]=true;}
    }
    int ticks=source->phases+(flat?0:(PN_RIPPLE_BANDS-1)*PN_DEVICE_RIPPLE_STEP);
    memset(carrier_luts,0,sizeof carrier_luts);memcpy(carrier_luts,source->luts,(size_t)source->phases*16u*4u);
    carrier=(EpdWaveformPhases){.phases=ticks,.luts=&carrier_luts[0][0][0],.phase_times=NULL};
    carrier_ranges[0]=&carrier;carrier_mode=(EpdWaveformMode){.type=(uint8_t)mode,.temp_ranges=1,.range_data=carrier_ranges};carrier_modes[0]=&carrier_mode;
    // 前导跳过只看载体：柔和波纹的同色迁移不驱动，载体里也清零，免得因其早起步少跳。/ Leading skip reads only the carrier: gentle ripples zero same-color transitions there too so their early start never shortens the skip.
    bool changed_only=mode==GL16_TYPE || !ghost_all;
    if(changed_only)for(int f=0;f<source->phases;f++)for(int v=0;v<16;v++)carrier_luts[f][v][v/4]&=(uint8_t)~(3u<<(6-2*(v%4)));
    carrier_wave=(EpdWaveform){.num_modes=1,.num_temp_ranges=1,.mode_data=carrier_modes,.temp_intervals=original->temp_intervals};
    active.flat=flat;active.white_push=white_push;
    active.source=source;active.rows=flat?NULL:memory->rows[direction];active.tables=memory->tables;active.difference=difference;
    active.selected=false;active.invalid=false;active.build=NULL;active.lookup=NULL;active.mode=mode;active.changed_only=changed_only;active.armed=true;
    *waveform=&carrier_wave;return true;
}
bool pn_device_ripple_select(int mode,pn_ripple_build_fn *build,pn_ripple_lookup_fn *lookup){
    if(!active.armed || !build || !lookup || !*build || !*lookup || !(mode&PACKING_1PPB_DIFFERENCE) || (mode&0x3f)!=active.mode)return false;
    active.build=*build;active.lookup=*lookup;active.selected=true;
    ghost_prepare((uint8_t *)active.difference);
    *build=ripple_build;*lookup=ripple_lookup;return true;
}
bool pn_device_ripple_end(void){
    bool ok=active.armed && active.selected && !active.invalid;
    // 清残影成功清空账本；失败的扫描状态未知，下一次清整页。/ A successful clean empties the ledger; a failed scan leaves unknown state, so the next clean covers the page.
    if(ok && active.mode==GC16_TYPE)pn_device_ripple_ghost_clear();else if(!ok)ghost_all=true;
    active.flat=false;active.white_push=false;
    active.armed=false;active.selected=false;active.build=NULL;active.lookup=NULL;active.rows=NULL;active.difference=NULL;
    return ok;
}

// 旋转只影响上游帧转换。向量查表只处理对齐的前段，最后 16 个像素按字节写到行末。
// Rotation happens upstream. Vectorize the aligned prefix and finish the last 16 pixels with byte stores.
_Static_assert(PN_RIPPLE_COLUMNS/4==304 && PN_RIPPLE_COLUMNS%64==0,"aligned E0470 scan row");
#if defined(ESP_PLATFORM) || defined(PN_TEST_ROW_VECTOR)
extern void calc_epd_input_1ppB_1k_S3_VE_aligned(const uint32_t *,uint8_t *,const uint8_t *,uint32_t);
#endif
_Static_assert(PN_RIPPLE_COLUMNS%(4*PN_RIPPLE_BANDS)==0,"whole packed groups per strip");
void IRAM_ATTR pn_device_pack_reader_bands(const uint8_t *src,uint8_t *out,uint8_t *const tables[PN_RIPPLE_BANDS],bool ascending){
    // 每带 152 像素，独立打包，避免跨带向量读取。/ Pack 152 pixels per band without vector reads across boundaries.
    for(unsigned strip=0;strip<PN_RIPPLE_BANDS;strip++){
        const uint32_t *t=(const uint32_t *)tables[ascending?strip:PN_RIPPLE_BANDS-1u-strip];
        for(unsigned group=0;group<PN_RIPPLE_COLUMNS/(4u*PN_RIPPLE_BANDS);group++,src+=4)
            *out++=(uint8_t)(t[src[0]]|(t[src[1]]<<2)|(t[src[2]]<<4)|(t[src[3]]<<6));
    }
}
void IRAM_ATTR pn_device_pack_line(const uint32_t *line,uint8_t *out,const uint8_t *lut,uint32_t width){
    const uint8_t *src=(const uint8_t *)line;
    const uint32_t *actions=(const uint32_t *)lut;
    if(width!=PN_RIPPLE_COLUMNS)return;
#if defined(ESP_PLATFORM) || defined(PN_TEST_ROW_VECTOR)
    if(!(((uintptr_t)line|(uintptr_t)out)&15u)){
        const uint32_t prefix=PN_RIPPLE_COLUMNS-16u;
        calc_epd_input_1ppB_1k_S3_VE_aligned(line,out,lut,prefix);
        src+=prefix;out+=prefix/4u;width-=prefix;
    }
#endif
    for(uint32_t i=0;i<width/4u;i++,src+=4){
        out[i]=(uint8_t)(actions[src[0]]|(actions[src[1]]<<2)|(actions[src[2]]<<4)|(actions[src[3]]<<6));
    }
}

#if defined(ESP_PLATFORM) || defined(PN_TEST_ROW_VECTOR)
#include "output_common/line_queue.h"
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#define PN_ROW_ALLOC(n) heap_caps_calloc((n),sizeof(uint8_t *),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)
#else
extern uint8_t **pn_test_row_alloc(int count);
#define PN_ROW_ALLOC(n) pn_test_row_alloc(n)
#endif
#include <stdlib.h>
/// 行指针表由供数任务和中断共享，按指针数放入片内，驱动仍负责原有行分配和队列销毁。
/// Keep the producer/ISR pointer array in internal RAM. The driver still owns row allocation and queue teardown.
LineQueue_t __real_lq_init(int count,int size);
LineQueue_t __wrap_lq_init(int count,int size){
    LineQueue_t queue=__real_lq_init(count,size);
    uint8_t **rows=PN_ROW_ALLOC(count);
    if(!rows)return queue;
    memcpy(rows,queue.bufs,count*sizeof(*rows));
    free(queue.bufs);
    queue.bufs=rows;
    return queue;
}
#endif
#ifdef ESP_PLATFORM
#include "output_common/lut.h"
#include "e0470_epaper_waveform.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
_Static_assert((int)MODE_PACKING_1PPB_DIFFERENCE==(int)PACKING_1PPB_DIFFERENCE && (int)MODE_GC16==(int)GC16_TYPE && (int)MODE_GL16==(int)GL16_TYPE,"epdiy mode values");

static struct {
    const uint8_t *difference;
    uint8_t *tables[PN_RIPPLE_BANDS];
    uint8_t row_band[PN_RIPPLE_ROWS];
    pn_ripple_lookup_fn lookup;
    bool armed,selected,invalid,landscape,ascending;
} reader_stagger;
static uint8_t reader_text_luts[E0470_GC16_FRAMES*64u] PN_EXT_BSS;

static void IRAM_ATTR reader_stagger_lookup(const uint32_t *line,uint8_t *out,const uint8_t *lut,uint32_t width){
    (void)lut;
    uintptr_t at=(uintptr_t)line,base=(uintptr_t)reader_stagger.difference;
    if(width!=PN_RIPPLE_COLUMNS || at<base || at-base>=(uintptr_t)PN_RIPPLE_ROWS*PN_RIPPLE_COLUMNS || (at-base)%PN_RIPPLE_COLUMNS){
        reader_stagger.invalid=true;
        memset(out,0,width/4u);
        return;
    }
    unsigned row=(unsigned)((at-base)/PN_RIPPLE_COLUMNS);
    if(reader_stagger.landscape){
        pn_device_pack_reader_bands((const uint8_t *)line,out,reader_stagger.tables,reader_stagger.ascending);
        return;
    }
    reader_stagger.lookup(line,out,reader_stagger.tables[reader_stagger.row_band[row]],width);
}

static void free_reader_tables(uint8_t *block,uint8_t **slots){
    if(block)heap_caps_free(block);
    else for(unsigned i=0;i<PN_READER_RIPPLE_GROUPS;i++)if(slots[i])heap_caps_free(slots[i]);
    memset(reader_stagger.tables,0,sizeof reader_stagger.tables);
}

bool pn_device_reader_ripple(EpdiyHighlevelState *hl,const EpdWaveform *wave,int temperature,bool reverse,enum EpdDrawError *result){
    if(!hl || !wave || !result || active.armed || reader_stagger.armed || !hl->difference_fb ||
       ((uintptr_t)hl->difference_fb&15u) || epd_get_rotation()!=EPD_ROT_INVERTED_PORTRAIT ||
       epd_width()!=PN_RIPPLE_COLUMNS || epd_height()!=PN_RIPPLE_ROWS)return false;
    const EpdWaveformPhases *original=e0470_waveform_phases(wave,MODE_GC16);
    if(!original || original->phases!=E0470_GC16_FRAMES || !original->luts || original->phase_times)return false;
    const unsigned caps=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
    const size_t table_size=EPD_1PPB_LUT_1K_SIZE,total=PN_READER_RIPPLE_GROUPS*table_size;
    if(heap_caps_get_free_size(caps)<total+16u*1024u)return false;
    if(!pn_reader_ripple_text_wave(original->luts,(unsigned)original->phases,reader_text_luts,sizeof reader_text_luts))return false;
    uint8_t *block=heap_caps_aligned_alloc(16,total,caps);
    uint8_t *slots[PN_READER_RIPPLE_GROUPS]={0};
    for(unsigned i=0;i<PN_READER_RIPPLE_GROUPS;i++){
        slots[i]=block?block+i*table_size:heap_caps_aligned_alloc(16,table_size,caps);
        if(!slots[i]){free_reader_tables(block,slots);return false;}
        memset(slots[i],0,table_size);
    }
    EpdWaveformPhases text=*original;text.luts=reader_text_luts;
    // 单拍载体只含保持动作。选表钩子未命中时可原样退回普通翻页。/ The single-tick carrier only holds, so a missing hook can fall back without changing the panel.
    static const uint8_t no_drive[64];
    EpdWaveformPhases single={.phases=1,.luts=no_drive};
    const EpdWaveformPhases *ranges[]={&single};
    EpdWaveformMode mode={.type=MODE_GC16,.temp_ranges=1,.range_data=ranges};
    const EpdWaveformMode *modes[]={&mode};
    EpdWaveform scan={.num_modes=1,.num_temp_ranges=1,.mode_data=modes,.temp_intervals=wave->temp_intervals};
    EpdRect area=epd_full_screen();
    epd_difference_image_cropped(hl->front_fb,hl->back_fb,area,hl->difference_fb,hl->dirty_lines,hl->dirty_columns);
    memset(hl->dirty_columns,0xff,PN_RIPPLE_COLUMNS/2u);
    for(unsigned row=0;row<PN_RIPPLE_ROWS;row++)reader_stagger.row_band[row]=(uint8_t)pn_reader_ripple_band(row,reverse);
    unsigned ticks=(unsigned)original->phases+PN_READER_RIPPLE_GROUPS-1u;
    int prefill=epd_lcd_prefill_lines();
    epd_lcd_set_prefill_lines(127);
    reader_stagger.landscape=pn_ui_landscape();
    reader_stagger.ascending=reverse!=(pn_ui_orientation()==PN_ORIENT_LANDSCAPE_L);
    reader_stagger.difference=hl->difference_fb;
    reader_stagger.armed=true;reader_stagger.invalid=false;
    bool attempted=false;
    int64_t started=esp_timer_get_time();
    for(unsigned tick=0;tick<ticks;tick++){
        int64_t before=esp_timer_get_time();
        // The preceding scan has drained. Only the oldest phase can be reused.
        uint8_t *current=slots[pn_reader_ripple_slot(tick,0)];
        if(tick<(unsigned)original->phases)epd_build_1ppB_lut_1k(current,&text,(int)tick);
        else memset(current,0,table_size);
        bool enabled[PN_RIPPLE_BANDS];
        for(unsigned b=0;b<PN_RIPPLE_BANDS;b++){
            unsigned delay=pn_reader_ripple_delay(b);
            enabled[b]=tick>=delay && tick-delay<(unsigned)original->phases;
            reader_stagger.tables[b]=slots[pn_reader_ripple_slot(tick,b)];
        }
        for(unsigned row=0;row<PN_RIPPLE_ROWS;row++)hl->dirty_lines[row]=reader_stagger.landscape || enabled[reader_stagger.row_band[row]];
        reader_stagger.selected=false;
        *result=epd_draw_base(area,hl->difference_fb,area,MODE_PACKING_1PPB_DIFFERENCE|MODE_GC16,
            temperature,hl->dirty_lines,hl->dirty_columns,&scan);
        if(reader_stagger.selected)attempted=true;
        if(!reader_stagger.selected || reader_stagger.invalid){
            if(attempted && *result==EPD_DRAW_SUCCESS)*result=EPD_DRAW_LOOKUP_NOT_IMPLEMENTED;
            break;
        }
        if(*result!=EPD_DRAW_SUCCESS)break;
        int64_t elapsed=esp_timer_get_time()-before;
        if(elapsed<PN_READER_RIPPLE_TICK_US)esp_rom_delay_us((uint32_t)(PN_READER_RIPPLE_TICK_US-elapsed));
    }
    reader_stagger.armed=false;reader_stagger.lookup=NULL;reader_stagger.difference=NULL;
    epd_lcd_set_prefill_lines(prefill);
    epd_leading_skip_discard();
    if(attempted && *result==EPD_DRAW_SUCCESS)memcpy(hl->back_fb,hl->front_fb,(size_t)PN_RIPPLE_ROWS*PN_RIPPLE_COLUMNS/2u);
    if(attempted)ESP_LOGI(PN_BRAND_NAME "Wave","Reader stagger bands=%u phases=%d ticks=%u reverse=%d wall=%lld ms result=0x%x",
        PN_RIPPLE_BANDS,original->phases,ticks,reverse,(long long)((esp_timer_get_time()-started)/1000),(unsigned)*result);
    free_reader_tables(block,slots);
    return attempted;
}
/// 链接包装：仅render.c对外部选表函数的引用被替换，非水波纹任务原样返回。
/// Link wrapper: only render.c's external selector reference is replaced; non-ripple jobs return unchanged.
/// 仅普通 1K 差分表走定长打包，波纹与其他打包方式保留各自的查表函数。
/// Only ordinary 1K difference tables use bounded packing. Keep ripple and other packing modes separate.
LutFunctionPair __real_find_lut_functions(enum EpdDrawMode mode,uint32_t size);
LutFunctionPair __wrap_find_lut_functions(enum EpdDrawMode mode,uint32_t size){
    LutFunctionPair pair=__real_find_lut_functions(mode,size);
    if(size<1024u)return pair;
    if(reader_stagger.armed && (mode&MODE_PACKING_1PPB_DIFFERENCE) && (mode&0x3f)==MODE_GC16 && pair.lookup_func){
        reader_stagger.lookup=pair.build_func==epd_build_1ppB_lut_1k?pn_device_pack_line:pair.lookup_func;reader_stagger.selected=true;
        pair.lookup_func=reader_stagger_lookup;
        return pair;
    }
    pn_ripple_build_fn build=pair.build_func;pn_ripple_lookup_fn lookup=pair.lookup_func;
    if(pn_device_ripple_select((int)mode,&build,&lookup)){pair.build_func=build;pair.lookup_func=lookup;}
    else if(pair.build_func==epd_build_1ppB_lut_1k && pair.lookup_func)pair.lookup_func=pn_device_pack_line;
    return pair;
}
#endif
