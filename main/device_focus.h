// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "pn_focus.h"

/// 切页时丢弃旧命中区，同页刷新保留焦点。/ Drop stale hit regions on navigation, retaining focus across redraws.
static inline void pn_device_focus_transition(pn_focus_t *focus,uint32_t previous,uint32_t next){
    if((previous&0xffffu)!=(next&0xffffu)){focus->index=-1;focus->count=0;}
}
