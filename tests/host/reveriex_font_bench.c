/* SPDX-License-Identifier: Apache-2.0
 * Host-only random access probe. Timings are not panel or TF card timings. */
#include "pn_font_chain.h"
#include "pn_text_file.h"
#include <stdio.h>
#include <assert.h>
#include <time.h>
#include <string.h>
int main(int argc,char **argv){
    assert(argc==2);
    for(unsigned window=512;window<=4096;window*=2){
        pn_pool_t p;assert(!pn_pool_init(&p,6u*1024*1024,NULL,NULL,NULL));
        pn_media_t m;pn_media_init(&m);assert(!pn_media_attach(&m,1));
        pn_media_lease_t lease={0};assert(!pn_media_acquire(&m,PN_MEDIA_READ,&lease));
        pn_text_file_t f={0};pn_text_source_t src;pn_font_t font={0};
        assert(!pn_text_file_open(&f,&m,&lease,argv[1],&src));
        assert(!pn_font_open_direct(&font,&p,&src,30));
        assert(!pn_text_file_cache_window(&src,window));
        for(unsigned pass=0;pass<3;pass++){
            unsigned long long reads=f.io_reads,bytes=f.io_bytes;clock_t t=clock();unsigned hits=0;
            for(unsigned i=0;i<240;i++){
                uint32_t cp=0x3400+(i*2539u)%6500u;
                int32_t advance;
                if(pn_font_advance(&font,cp,&advance)!=PN_OK)continue;
                hits++;
                if(pass)assert(pn_font_warm(&font,cp,0)==PN_OK);
            }
            printf("window=%u pass=%u hits=%u reads=%llu bytes=%llu cpu_ms=%.2f peak=%zu\n",
                window,pass,hits,f.io_reads-reads,f.io_bytes-bytes,1000.0*(clock()-t)/CLOCKS_PER_SEC,p.peak);
        }
        pn_font_close(&font);assert(!pn_text_file_close(&f) && !pn_media_release(&m,&lease) && !p.used);
    }
}
