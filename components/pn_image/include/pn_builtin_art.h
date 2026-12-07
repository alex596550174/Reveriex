/* SPDX-License-Identifier: Apache-2.0
 * 中文：固件内置图像；不访问TF或显示硬件。 / English: firmware artwork without SD or display hardware access.
 */
#pragma once
#include "pn_image.h"
#include "pn_reading_background.h"
/// 解压原生16灰阶书签底图；不分配、不读文件。 / Expand the native sixteen-gray bookmark background without allocations or file reads.
pn_status_t pn_bookmark_art_draw(pn_frame_t *frame);
/// 按持久ID取名称；旧移除款为无，越界返回NULL。/ Name by persistent ID; retired legacy artwork is None and invalid IDs return NULL.
const char *pn_reading_background_name(unsigned index);
/// 原生16灰阶压缩背景缩放至指定矩形，不分配、不读TF；0清为白底。/ Scale compressed native sixteen-gray art into a rectangle without allocation or SD IO; zero clears to white.
pn_status_t pn_reading_background_rect(unsigned index,pn_frame_t *frame,int x,int y,int width,int height);
/// 原生阅读画布背景，0与原白底完全一致。/ Native reader background; zero exactly preserves the original white paper.
pn_status_t pn_reading_background_draw(unsigned index,pn_frame_t *frame);
/// 恢复原生背景的行带，带外像素不变；用于时钟更新，无分配。/ Restore a native background band, preserving pixels outside it; allocation-free clock updates.
pn_status_t pn_reading_background_region(unsigned index,pn_frame_t *frame,int y,int height);
/// 只恢复指定矩形内的背景原像素。/ Restore only the clipped rectangle of the positioned artwork.
pn_status_t pn_reading_background_clip(unsigned,pn_frame_t *,int x,int y,int w,int h,int top,int bottom,int left,int right);
/// 带四周边距的原生背景绘制（边距外留白，无分配）。/ Native reading background with four-side margins (white outside margins, allocation-free).
pn_status_t pn_reading_background_draw_margins(unsigned index,pn_frame_t *frame,int top,int bottom,int left,int right);
/// 带四周边距的原生背景行带恢复（带外像素不变，无分配）。/ Restore a band of a native background with four-side margins, preserving pixels outside the band.
pn_status_t pn_reading_background_region_margins(unsigned index,pn_frame_t *frame,int y,int height,int top,int bottom,int left,int right);
