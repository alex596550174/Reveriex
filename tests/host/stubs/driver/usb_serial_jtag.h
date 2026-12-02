/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
typedef struct {
    size_t rx_buffer_size,tx_buffer_size; ///< 测试串口队列尺寸 / Test serial buffer sizes
} usb_serial_jtag_driver_config_t;
/// 测试替换的 SDK 入口。 / SDK entry points replaced by the serial test.
bool usb_serial_jtag_is_driver_installed(void);
esp_err_t usb_serial_jtag_driver_install(usb_serial_jtag_driver_config_t *config);
esp_err_t usb_serial_jtag_driver_uninstall(void);
int usb_serial_jtag_read_bytes(void *buffer,uint32_t length,unsigned timeout);
