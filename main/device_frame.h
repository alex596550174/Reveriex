/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_follow.h"
#include "pn_frame.h"
#include "pn_orientation.h"
#include "pn_types.h"
#include "pn_feedback.h"
/// 按指定方向转换逻辑灰度帧为板级1216×684物理布局，不分配内存。
/// Convert a logical grayscale frame to the board's 1216×684 physical layout for the given orientation without allocations.
pn_status_t pn_device_frame_copy_orient(pn_orientation_t orient,const pn_frame_t *source,uint8_t *destination,size_t capacity);
/// 按当前全局方向转换逻辑灰度帧为板级1216×684物理布局，不分配内存。
/// Convert a logical grayscale frame to the board's 1216×684 physical layout using the active orientation without allocations.
pn_status_t pn_device_frame_copy(const pn_frame_t *source,uint8_t *destination,size_t capacity);
/// 逻辑坐标中的矩形；width为0表示无变化。/ Rectangle in logical coordinates; zero width means no change.
typedef struct {int x,y,width,height;} pn_device_box_t;
#define PN_DEVICE_ROW_MASK_BYTES ((684u+7u)/8u) ///< 684个板级行的脏位图字节数 / Dirty bitmap bytes for 684 board rows
/// 比较板级布局的目标帧与已显示帧（如epdiy前/后缓冲），给出逻辑坐标外接框并外扩margin像素；不分配。
/// Compare board-layout target and shown buffers (such as epdiy front/back), returning the logical bounding box grown by margin pixels; no allocations.
pn_status_t pn_device_frame_dirty(const uint8_t *target,const uint8_t *shown,size_t capacity,int margin,pn_device_box_t *box);
/// 按指定方向计算脏区外接框与每物理行脏位图。/ Compute the logical dirty box and per-physical-row mask for a specific orientation.
pn_status_t pn_device_frame_dirty_mask_orient(pn_orientation_t orient,const uint8_t *target,const uint8_t *shown,size_t capacity,int margin,pn_device_box_t *box,uint8_t *rows,size_t row_bytes);
/// 与pn_device_frame_dirty相同，并额外输出每行是否变化的位图；rows为NULL时行为不变。
/// Same as pn_device_frame_dirty plus a per-row changed bitmap; rows NULL keeps the original behavior.
pn_status_t pn_device_frame_dirty_mask(const uint8_t *target,const uint8_t *shown,size_t capacity,int margin,pn_device_box_t *box,uint8_t *rows,size_t row_bytes);
/// 按指定方向将板级布局帧还原为逻辑帧，不分配。/ Restore a board-layout buffer into a logical frame for a specific orientation without allocations.
pn_status_t pn_device_frame_restore_orient(pn_orientation_t orient,const uint8_t *source,size_t capacity,pn_frame_t *destination);
/// 把板级布局帧还原为当前方向的逻辑帧（pn_device_frame_copy的逆变换），不分配。/ Restore a board-layout buffer into a logical frame (the inverse of pn_device_frame_copy) without allocations.
pn_status_t pn_device_frame_restore(const uint8_t *source,size_t capacity,pn_frame_t *destination);
/// 按指定方向仅复制板级参考中的逻辑区域到独立局部帧。/ Copy a logical region from a board buffer for a specific orientation.
pn_status_t pn_device_frame_extract_orient(pn_orientation_t orient,const uint8_t *source,size_t capacity,pn_feedback_box_t box,pn_frame_t *out);
/// 仅复制板级参考中的逻辑区域到独立局部帧，奇偶边界不读写邻像素。/ Copy only a logical region of a board reference into an independent local frame, preserving odd-boundary neighbors.
pn_status_t pn_device_frame_extract(const uint8_t *,size_t,pn_feedback_box_t,pn_frame_t *);
/// 按指定方向将局部帧覆盖写入板级目标。/ Patch a local frame into a board buffer for a specific orientation.
pn_status_t pn_device_frame_patch_orient(pn_orientation_t orient,const pn_frame_t *source,pn_feedback_box_t box,uint8_t *out,size_t capacity);
/// 局部帧旋转覆盖板级目标，只修改区域内半字节；拒绝重叠存储。/ Rotate a local patch into the board target, changing only in-region nibbles and rejecting overlapping storage.
pn_status_t pn_device_frame_patch(const pn_frame_t *,pn_feedback_box_t,uint8_t *,size_t);
/// 按指定方向将逐相只读job转换为原生8bit差分及脏行列。/ Convert a phase job to native 8-bit differences for a specific orientation.
pn_status_t pn_device_follow_difference_orient(pn_orientation_t orient,const pn_follow_job_t *job,uint8_t *difference,size_t capacity,bool *lines,uint8_t *columns);
/// 逐相只读job转换为原生8bit差分及脏行列；0x88保持，原job未变，未扫描不确认。/ Convert a read-only phase job to native 8-bit differences and dirty rows/columns; 0x88 holds, preserving the job without confirming an unscanned phase.
pn_status_t pn_device_follow_difference(const pn_follow_job_t *,uint8_t *,size_t,bool *,uint8_t *);
