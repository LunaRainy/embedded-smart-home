// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include "esp_err.h"
#define BSP_USB_HOST_POWER_MODE_USB_DEV 0
esp_err_t bsp_usb_host_start(int mode, bool limit);
