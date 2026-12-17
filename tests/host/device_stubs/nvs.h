// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "esp_err.h"
#include <stdint.h>
typedef unsigned nvs_handle_t;
enum { NVS_READONLY, NVS_READWRITE };
static uint32_t stub_day;
static unsigned stub_commits;
static inline esp_err_t nvs_open(const char *ns,int mode,nvs_handle_t *h){
    (void)ns;*h=1;return mode==NVS_READONLY && !stub_day?ESP_FAIL:ESP_OK;
}
static inline esp_err_t nvs_get_u32(nvs_handle_t h,const char *key,uint32_t *out){
    (void)h;(void)key;*out=stub_day;return stub_day?ESP_OK:ESP_FAIL;
}
static inline esp_err_t nvs_set_u32(nvs_handle_t h,const char *key,uint32_t value){
    (void)h;(void)key;stub_day=value;return ESP_OK;
}
static inline esp_err_t nvs_commit(nvs_handle_t h){(void)h;stub_commits++;return ESP_OK;}
static inline void nvs_close(nvs_handle_t h){(void)h;}
