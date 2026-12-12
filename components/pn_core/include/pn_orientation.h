/*
 * SPDX-FileCopyrightText: 2026 pico_nano contributors
 * SPDX-License-Identifier: Apache-2.0
 * 中文：全局屏幕方向与运行时逻辑视口契约，以及触控/三键方向映射纯函数。
 * English: global display orientation and runtime logical viewport contract, plus pure touch/three-key mapping helpers.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/// 屏幕显示方向枚举 / Display orientation enum
typedef enum {
    PN_ORIENT_PORTRAIT = 0,    ///< 竖屏 684×1216（三键在底，270°）/ Portrait 684x1216 (keys at bottom, 270 deg)
    PN_ORIENT_LANDSCAPE_R = 1, ///< 右手横屏 1216×684（三键在右，0°原生）/ Right-hand landscape 1216x684 (keys on right, 0 deg native)
    PN_ORIENT_LANDSCAPE_L = 2, ///< 左手横屏 1216×684（三键在左，180°预留）/ Left-hand landscape 1216x684 (keys on left, 180 deg reserved)
    PN_ORIENT_COUNT = 3
} pn_orientation_t;

/// 设置当前运行时屏幕方向（启动或测试初始化时调用）。/ Set active runtime orientation (at startup or test setup).
void pn_ui_set_orientation(pn_orientation_t orient);
/// 读取当前运行时屏幕方向。/ Read active runtime orientation.
pn_orientation_t pn_ui_orientation(void);
/// 当前逻辑画布宽度（684 或 1216）。/ Active logical canvas width (684 or 1216).
int pn_ui_width(void);
/// 当前逻辑画布高度（1216 或 684）。/ Active logical canvas height (1216 or 684).
int pn_ui_height(void);
/// 当前逻辑画布行步长字节（342 或 608）。/ Active logical canvas stride in bytes (342 or 608).
size_t pn_ui_stride(void);
/// 当前是否处于横屏模式（右手或左手横屏）。/ Whether landscape mode (right-hand or left-hand) is active.
bool pn_ui_landscape(void);

/// 把 CST836U 原始显示坐标（tx∈[0..683], ty∈[0..1215]，含过渡带 ty∈[1216..1299]）变换到指定方向的逻辑坐标。
/// Transform raw CST836U display coordinates (including the chin band 1216..1299) into logical coordinates for the given orientation.
void pn_orient_map_touch(pn_orientation_t orient, int raw_x, int raw_y, int *out_x, int *out_y);

/// 把 CST836U 原始电容三键编号（0=KEY_1, 1=KEY_2, 2=KEY_3）映射为当前方向下的人体工学逻辑键号（0=上/左/上页, 1=中键, 2=下/右/下页）。
/// 右手横屏：上键(KEY_3)->0(上页)、中键(KEY_2)->1(中键)、下键(KEY_1)->2(下页)。
/// 左手横屏：上键(KEY_1)->0(上页)、中键(KEY_2)->1(中键)、下键(KEY_3)->2(下页)。
/// Map raw CST836U capacitive key index (0/1/2) to ergonomic logical key index for the orientation.
int pn_orient_map_key(pn_orientation_t orient, int raw_key);
