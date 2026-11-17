// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
typedef void *cdc_acm_dev_hdl_t;
typedef struct { int type; } cdc_acm_host_dev_event_data_t;
enum { CDC_ACM_HOST_DEVICE_DISCONNECTED, CDC_ACM_HOST_ERROR };
typedef struct {
    unsigned driver_task_stack_size, driver_task_priority;
    int xCoreID;
} cdc_acm_host_driver_config_t;
typedef struct {
    unsigned connection_timeout_ms;
    size_t out_buffer_size, in_buffer_size;
    void (*event_cb)(const cdc_acm_host_dev_event_data_t *, void *);
    bool (*data_cb)(const uint8_t *, size_t, void *);
    void *user_arg;
} cdc_acm_host_device_config_t;
typedef struct {
    uint32_t dwDTERate;
    uint8_t bCharFormat, bParityType, bDataBits;
} cdc_acm_line_coding_t;
esp_err_t cdc_acm_host_install(const cdc_acm_host_driver_config_t *cfg);
esp_err_t cdc_acm_host_close(cdc_acm_dev_hdl_t dev);
esp_err_t cdc_acm_host_line_coding_set(cdc_acm_dev_hdl_t dev, const cdc_acm_line_coding_t *coding);
esp_err_t cdc_acm_host_set_control_line_state(cdc_acm_dev_hdl_t dev, bool dtr, bool rts);
esp_err_t cdc_acm_host_data_tx_blocking(cdc_acm_dev_hdl_t dev, const uint8_t *data, size_t length, uint32_t timeout);
