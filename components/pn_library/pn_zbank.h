/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：内置压缩游戏题库与入口图标的按需解压缓存，复用 pn_font_zbank 的 PSRAM 工作区，零片内 DRAM 增量。
 * English: On-demand unpack cache for DEFLATE-compressed game banks and entry icons, reusing pn_font_zbank PSRAM scratch with zero internal DRAM delta.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

/// 按需解压只读原始 DEFLATE-9 资源并返回缓存指针；同一资源连续查询零开销命中，切换资源时覆写单槽缓存。
/// Unpack a read-only raw-DEFLATE-9 asset on demand and return the cached buffer; repeated calls for the same asset hit in O(1).
const uint8_t *pn_library_zbank_unpack(const uint8_t *zbytes, size_t zsize, size_t raw_size);
