/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：内置游戏题库与入口图标的单槽按需 DEFLATE 解压缓存（常驻 PSRAM 20 KiB，零片内 DRAM 占用）。
 * English: Single-slot on-demand DEFLATE unpack cache for game banks and entry icons (20 KiB in PSRAM, zero internal DRAM).
 */
#include "pn_zbank.h"
#include "pn_font_zbank.h"
#include "pn_mem_attr.h"

#define PN_LIBRARY_ZBANK_MAX (20u * 1024u) ///< 覆盖最大单题库（400 题数独 19,232 B）/ Covers largest single bank (400-puzzle Sudoku = 19,232 B)

static uint8_t zbank_buf[PN_LIBRARY_ZBANK_MAX] PN_EXT_BSS_ATTR;
static const uint8_t *zbank_owner;
static size_t zbank_len;

const uint8_t *pn_library_zbank_unpack(const uint8_t *zbytes, size_t zsize, size_t raw_size) {
    if (!zbytes || !zsize || !raw_size || raw_size > PN_LIBRARY_ZBANK_MAX) return NULL;
    if (zbank_owner == zbytes && zbank_len == raw_size) return zbank_buf;
    zbank_owner = NULL;
    zbank_len = 0;
    if (pn_font_zbank_inflate(zbytes, zsize, zbank_buf, raw_size) != PN_OK) return NULL;
    zbank_owner = zbytes;
    zbank_len = raw_size;
    return zbank_buf;
}
