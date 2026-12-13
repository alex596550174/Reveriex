/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "pn_style.h"
#include "pn_font_preferences.h"
#include "pn_input_prefs.h"

#define PN_LAYOUT_SLOTS 16 ///< 可命名的本机方案数（2列×8行 / 横屏4列×4行共享16槽） / Named device-local layouts (16 shared slots)
#define PN_LAYOUT_NAME 49 ///< 含终止符的 UTF-8 名称容量 / UTF-8 name capacity including NUL
/// 排版方案方向标记（16 槽共享，不翻倍槽位）/ Orientation tag for shared 16-slot layout profiles
typedef enum {
    PN_LAYOUT_TAG_PORTRAIT = 0,    ///< 竖屏方案 / Portrait profile
    PN_LAYOUT_TAG_LAND_SINGLE = 1, ///< 横屏单栏方案 / Landscape single-column profile
    PN_LAYOUT_TAG_LAND_DUAL = 2,   ///< 横屏双栏方案 / Landscape dual-column profile
    PN_LAYOUT_TAG_COUNT = 3
} pn_layout_orient_tag_t;
typedef struct {
    pn_style_t style; ///< 排版与纸张 / Typography and paper
    pn_font_preferences_t fonts; ///< 实际正文字体和回退字体 / Concrete body and fallback fonts
    pn_status_bar_prefs_t bars; ///< 阅读栏及其槽位 / Reading bars and their slots
    uint8_t orient_tag; ///< 方向标记（pn_layout_orient_tag_t，旧记录读为 0=竖屏）/ Orientation tag (legacy records read as 0=portrait)
} pn_layout_profile_t;
typedef enum { PN_LAYOUT_STYLE, PN_LAYOUT_FONTS, PN_LAYOUT_BARS } pn_layout_part_t;
/// 绑定当前生效的配置组，无组时沿用旧路径。/ Bind the active group or the original files for an ungrouped scope.
pn_status_t pn_layout_part_files(pn_journal_files_t *,pn_media_t *,const pn_media_lease_t *,const char *root,const pn_book_id_t *book,pn_layout_part_t,pn_journal_io_t *);
/// 一次开书内，同一作用域的各部分共用选择器快照。零初始化，禁止跨书或写操作复用。
/// Share one selector snapshot for parts of one scope during open. Zero initialize and discard on exit or mutation.
typedef enum { PN_LAYOUT_UNRESOLVED, PN_LAYOUT_LEGACY, PN_LAYOUT_BANK_A, PN_LAYOUT_BANK_B } pn_layout_bank_t;
/// 首次解析当前组，后续绑定到同一组的文件。/ Resolve the selector on first use and bind subsequent parts to that bank.
pn_status_t pn_layout_open_part(pn_layout_bank_t *,pn_journal_files_t *,pn_media_t *,const pn_media_lease_t *,const char *root,const pn_book_id_t *book,pn_layout_part_t,pn_journal_io_t *);
/// 读取槽位名称，空槽返回 EMPTY。/ Read a slot name, returning EMPTY for an unused slot.
pn_status_t pn_layout_name(pn_media_t *,const char *root,unsigned slot,char name[PN_LAYOUT_NAME]);
/// 读取槽位名称与轻量方向标记，空槽返回 EMPTY。/ Read slot name and lightweight orientation tag; EMPTY if unused.
pn_status_t pn_layout_slot_info(pn_media_t *,const char *root,unsigned slot,char name[PN_LAYOUT_NAME],uint8_t *tag);
/// 返回当前运行时方向与横屏分栏模式对应的方案方向标记。/ Return the layout orientation tag matching current orientation & column mode.
pn_layout_orient_tag_t pn_layout_current_tag(void);
/// 跨向载入安全钳位：保留全部字体与样式参数，仅按目标方向对正文/状态栏上下边距做安全钳位。
/// Cross-orientation safe clamping: preserves all font & typography fields, clamping vertical body/status-bar margins for target orientation.
void pn_layout_clamp_for_orientation(pn_layout_profile_t *v,pn_orientation_t orient);
/// 完整读回一个方案。/ Read the entire named layout.
pn_status_t pn_layout_load(pn_media_t *,const char *root,pn_pool_t *,unsigned slot,pn_layout_profile_t *);
/// 同步保存到指定槽位，三部分均成功后切换。/ Save into a slot and publish only after all three parts are durable.
pn_status_t pn_layout_save(pn_media_t *,const char *root,pn_pool_t *,unsigned slot,const char *name,const pn_layout_profile_t *);
/// 仅更改方案名称。/ Rename a layout without capturing the current settings.
pn_status_t pn_layout_rename(pn_media_t *,const char *root,unsigned slot,const char *name);
/// 原子切换当前书或全局的整组配置。/ Atomically switch all preferences for one book or the global scope.
pn_status_t pn_layout_install(pn_media_t *,const char *root,pn_pool_t *,const pn_book_id_t *book,const pn_layout_profile_t *);
/// 让整组本书设置重新跟随全局；非方案书籍返回 EMPTY。/ Restore global inheritance for a grouped book; EMPTY if it has never used a group.
pn_status_t pn_layout_follow_global(pn_media_t *,const char *root,const pn_book_id_t *book);
