/* SPDX-License-Identifier: Apache-2.0
 * TinyUSB serializes MSC callbacks on its task. During the initial read-only
 * phase overlap one SD transfer with USB IN. Never speculate after a write.
 * The worker never touches the USB endpoint, sense data, or filesystem. */
enum { AHEAD_SECTOR=512, AHEAD_BYTES=8192 };
static struct {
    uint8_t *buffer;
    uint32_t lba, expected, capacity, hits, misses, errors;
    bool pending, valid, enabled;
#ifndef PN_USB_BOARD_STUB
    TaskHandle_t task;
    SemaphoreHandle_t done;
#endif
} ahead;

#ifndef PN_USB_BOARD_STUB
static void ahead_worker(void *arg){
    sdmmc_card_t *card=arg;
    for(;;){
        uint32_t command=ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        if(command==2){
            xSemaphoreGive(ahead.done);
            vTaskDelete(NULL);
            return;
        }
        ahead.valid=sdmmc_read_sectors(card,ahead.buffer,ahead.lba,AHEAD_BYTES/AHEAD_SECTOR)==ESP_OK;
        xSemaphoreGive(ahead.done);
    }
}
#endif

static void ahead_begin(void){
    memset(&ahead,0,sizeof ahead);
#ifdef PN_USB_BOARD_STUB
    static uint8_t data[AHEAD_BYTES];
    ahead.buffer=data;
    ahead.capacity=1024;
#else
    if(board.card->csd.sector_size!=AHEAD_SECTOR || board.card->csd.capacity<=0)return;
    ahead.capacity=(uint32_t)board.card->csd.capacity;
    ahead.buffer=heap_caps_malloc(AHEAD_BYTES,MALLOC_CAP_DMA|MALLOC_CAP_INTERNAL);
    if(!ahead.buffer)return;
    ahead.done=xSemaphoreCreateBinary();
    if(!ahead.done || xTaskCreatePinnedToCore(ahead_worker,"msc-ahead",4096,board.card,5,&ahead.task,0)!=pdPASS){
        if(ahead.done)vSemaphoreDelete(ahead.done);
        heap_caps_free(ahead.buffer);
        memset(&ahead,0,sizeof ahead);
        return;
    }
#endif
    ahead.enabled=true;
}
static void ahead_wait(void){
    if(!ahead.pending)return;
#ifndef PN_USB_BOARD_STUB
    xSemaphoreTake(ahead.done,portMAX_DELAY);
#endif
    ahead.pending=false;
    if(!ahead.valid){ahead.errors++;ahead.enabled=false;}
}
static void ahead_disable(void){
    ahead_wait();
    ahead.valid=false;
    ahead.enabled=false;
}
static void ahead_end(void){
    ahead_disable();
#ifndef PN_USB_BOARD_STUB
    if(ahead.task){
        xTaskNotify(ahead.task,2,eSetValueWithOverwrite);
        xSemaphoreTake(ahead.done,portMAX_DELAY);
        vSemaphoreDelete(ahead.done);
        heap_caps_free(ahead.buffer);
    }
#endif
    memset(&ahead,0,sizeof ahead);
}
static int32_t ahead_read(uint8_t lun,uint32_t lba,uint32_t offset,void *data,uint32_t bytes){
    ahead_wait();
    if(!ahead.enabled || lun || offset || !data || !bytes || bytes>AHEAD_BYTES || bytes%AHEAD_SECTOR){
        ahead.valid=false;
        ahead.expected=0;
        return __real_tud_msc_read10_cb(lun,lba,offset,data,bytes);
    }
    bool sequential=ahead.expected && ahead.expected==lba;
    int32_t result;
    if(ahead.valid && ahead.lba==lba){
        memcpy(data,ahead.buffer,bytes);
        ahead.hits++;
        result=(int32_t)bytes;
    }else{
        ahead.misses++;
        result=__real_tud_msc_read10_cb(lun,lba,offset,data,bytes);
    }
    ahead.valid=false;
    uint64_t end=(uint64_t)lba+bytes/AHEAD_SECTOR;
    ahead.expected=result==(int32_t)bytes && end<ahead.capacity?(uint32_t)end:0;
    if(sequential && ahead.expected && end+AHEAD_BYTES/AHEAD_SECTOR<=ahead.capacity){
        ahead.lba=ahead.expected;
        ahead.pending=true;
#ifdef PN_USB_BOARD_STUB
        ahead.valid=sdmmc_read_sectors(board.card,ahead.buffer,ahead.lba,AHEAD_BYTES/AHEAD_SECTOR)==ESP_OK;
#else
        xTaskNotify(ahead.task,1,eSetValueWithOverwrite);
#endif
    }
    return result;
}
