/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：全局屏幕方向与逻辑视口契约实现（零堆分配，无内部 DRAM 大状态）。
 * English: global display orientation and logical viewport contract implementation (zero heap allocation, negligible DRAM).
 */
#include "pn_orientation.h"
#include "pn_hardware.h"
#include <stdatomic.h>

static atomic_int active_orientation = PN_ORIENT_PORTRAIT;

void pn_ui_set_orientation(pn_orientation_t orient) {
    if ((unsigned)orient >= PN_ORIENT_COUNT) orient = PN_ORIENT_PORTRAIT;
    atomic_store_explicit(&active_orientation, (int)orient, memory_order_release);
}

pn_orientation_t pn_ui_orientation(void) {
    int v = atomic_load_explicit(&active_orientation, memory_order_acquire);
    return (unsigned)v < PN_ORIENT_COUNT ? (pn_orientation_t)v : PN_ORIENT_PORTRAIT;
}

bool pn_ui_landscape(void) {
    return pn_ui_orientation() != PN_ORIENT_PORTRAIT;
}

int pn_ui_width(void) {
    return pn_ui_landscape() ? PN_HW_HEIGHT : PN_HW_WIDTH;
}

int pn_ui_height(void) {
    return pn_ui_landscape() ? PN_HW_WIDTH : PN_HW_HEIGHT;
}

size_t pn_ui_stride(void) {
    return (size_t)pn_ui_width() / 2u;
}

void pn_orient_map_touch(pn_orientation_t orient, int raw_x, int raw_y, int *out_x, int *out_y) {
    if (!out_x || !out_y) return;
    if (orient == PN_ORIENT_LANDSCAPE_R) {
        int ty = raw_y >= (int)PN_HW_HEIGHT ? ((int)PN_HW_HEIGHT - 1) : (raw_y < 0 ? 0 : raw_y);
        int tx = raw_x >= (int)PN_HW_WIDTH ? ((int)PN_HW_WIDTH - 1) : (raw_x < 0 ? 0 : raw_x);
        *out_x = ty;
        *out_y = ((int)PN_HW_WIDTH - 1) - tx;
    } else if (orient == PN_ORIENT_LANDSCAPE_L) {
        int ty = raw_y >= (int)PN_HW_HEIGHT ? ((int)PN_HW_HEIGHT - 1) : (raw_y < 0 ? 0 : raw_y);
        int tx = raw_x >= (int)PN_HW_WIDTH ? ((int)PN_HW_WIDTH - 1) : (raw_x < 0 ? 0 : raw_x);
        *out_x = ((int)PN_HW_HEIGHT - 1) - ty;
        *out_y = tx;
    } else {
        *out_x = raw_x;
        *out_y = raw_y;
    }
}

int pn_orient_map_key(pn_orientation_t orient, int raw_key) {
    if (raw_key < 0 || raw_key > 2) return raw_key;
    if (orient == PN_ORIENT_LANDSCAPE_R) {
        return raw_key == 0 ? 2 : (raw_key == 2 ? 0 : 1);
    }
    return raw_key;
}
