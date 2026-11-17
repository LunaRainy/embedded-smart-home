// SPDX-License-Identifier: MIT
#pragma once
#include "usb/cdc_acm_host.h"
// Values from the pinned Espressif CH34x 2.2.1 public header.
#define CH340_PID 0x7522
#define CH340_PID_1 0x7523
esp_err_t ch34x_vcp_open(uint16_t pid, uint8_t interface_idx,
                         const cdc_acm_host_device_config_t *cfg,
                         cdc_acm_dev_hdl_t *dev);
