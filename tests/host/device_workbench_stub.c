/* SPDX-License-Identifier: Apache-2.0 */
#include "pn_workbench.h"
// 主机设备桩没有芯片串口。/ The device harness has no chip serial peripheral.
bool pn_device_workbench_open(void){return false;}
void pn_device_workbench_close(void){}
void pn_device_workbench_poll(pn_workbench_t *work,uint64_t now){(void)work;(void)now;}
