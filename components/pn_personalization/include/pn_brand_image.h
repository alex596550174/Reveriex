/* SPDX-License-Identifier: Apache-2.0
 * 中文：共用的内置品牌图；构建时预处理，运行时只绘制。
 * English: shared built-in brand art, preprocessed at build time and drawn only at runtime.
 */
#pragma once
#include "pn_types.h"
#include "pn_frame.h"
/// 将684×1216画布填白，无分配或文件读取。 / Clear the 684×1216 default lock frame to white without allocations or file reads.
pn_status_t pn_brand_image_render(pn_frame_t *frame);
/// 在品牌图右下角以内置5×7点阵绘制“v版本”，只支持数字与点；不分配、不读文件，非法字符不改帧。
/// Draw "v<version>" in the bottom-right corner with built-in 5×7 glyphs (digits and dots only), without allocations or file reads; invalid characters leave the frame unchanged.
pn_status_t pn_brand_version_render(pn_frame_t *frame,const char *version);
