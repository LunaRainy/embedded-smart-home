// SPDX-License-Identifier: MIT
// Executes production USB glue against host shims, not a USB/electrical emulator.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "home_usb.h"
#include "usb/vcp_ch34x.h"
#include "freertos/queue.h"

struct mock_queue {
    unsigned capacity, item_size, count, head;
    unsigned char items[16][256];
};
static struct mock_queue queue;
static uint32_t clock_ms;
static unsigned opens, closes, control_calls;
static esp_err_t open_result = ESP_ERR_NOT_FOUND;
static esp_err_t coding_result, control_result, tx_result;
static cdc_acm_host_device_config_t callbacks;
static char sent[HL_FRAME_MAX + 1];
static int mock_device;

int64_t esp_timer_get_time(void) { return (int64_t)clock_ms * 1000; }
QueueHandle_t xQueueCreate(unsigned count, unsigned item_size)
{
    assert(count <= 16 && item_size <= sizeof(queue.items[0]));
    queue = (struct mock_queue){.capacity=count, .item_size=item_size};
    return &queue;
}
int xQueueSend(QueueHandle_t q, const void *item, unsigned timeout)
{
    (void)timeout;
    if (q->count == q->capacity) return 0;
    memcpy(q->items[(q->head + q->count++) % q->capacity], item, q->item_size);
    return 1;
}
int xQueueReceive(QueueHandle_t q, void *item, unsigned timeout)
{
    (void)timeout;
    if (!q->count) return 0;
    memcpy(item, q->items[q->head], q->item_size);
    q->head = (q->head + 1) % q->capacity;
    --q->count;
    return 1;
}
int xQueueReset(QueueHandle_t q) { q->count = q->head = 0; return 1; }
esp_err_t bsp_usb_host_start(int mode, bool limit)
{ (void)mode; (void)limit; return ESP_OK; }
esp_err_t cdc_acm_host_install(const cdc_acm_host_driver_config_t *cfg)
{ assert(cfg->driver_task_stack_size >= 4096); return ESP_OK; }
esp_err_t ch34x_vcp_open(uint16_t pid, uint8_t interface_idx,
                         const cdc_acm_host_device_config_t *cfg, cdc_acm_dev_hdl_t *dev)
{
    ++opens;
    assert(pid == 0x7523 && interface_idx == 0);
    assert(cfg->data_cb && cfg->event_cb && cfg->connection_timeout_ms == 100);
    callbacks = *cfg;
    *dev = open_result == ESP_OK ? &mock_device : NULL;
    return open_result;
}
esp_err_t cdc_acm_host_close(cdc_acm_dev_hdl_t dev)
{ assert(dev == &mock_device); ++closes; return ESP_OK; }
esp_err_t cdc_acm_host_line_coding_set(cdc_acm_dev_hdl_t dev, const cdc_acm_line_coding_t *coding)
{
    assert(dev == &mock_device);
    assert(coding->dwDTERate == 115200 && coding->bDataBits == 8);
    assert(coding->bCharFormat == 0 && coding->bParityType == 0);
    return coding_result;
}
esp_err_t cdc_acm_host_set_control_line_state(cdc_acm_dev_hdl_t dev, bool dtr, bool rts)
{ assert(dev == &mock_device && !dtr && !rts); ++control_calls; return control_result; }
esp_err_t cdc_acm_host_data_tx_blocking(cdc_acm_dev_hdl_t dev, const uint8_t *data, size_t length, uint32_t timeout)
{
    assert(dev == &mock_device && length < sizeof(sent) && timeout == 150);
    memcpy(sent, data, length);
    sent[length] = '\0';
    return tx_result;
}

int main(void)
{
    hl_message_t message, hello = {.type=HL_HELLO, .v={123}};
    uint32_t received_ms = 0;
    bool attached = true;
    char frame[HL_FRAME_MAX + 1];
    size_t length = hl_encode(&hello, frame, sizeof(frame));
    assert(length > 2 && home_usb_start() == ESP_OK);
    assert(!home_usb_poll(&message, &attached, &received_ms) && !attached && opens == 1);
    clock_ms = 999;
    open_result = ESP_OK;
    assert(!home_usb_poll(&message, &attached, &received_ms) && !attached && opens == 1);
    clock_ms = 1000;
    assert(!home_usb_poll(&message, &attached, &received_ms) && attached && opens == 2);
    assert(control_calls == 1 && home_usb_send(&hello) && strcmp(sent, frame) == 0);

    // Fragmented bytes retain the callback time of frame completion, even if polled late.
    clock_ms = 1010;
    assert(callbacks.data_cb((const uint8_t *)frame, 2, NULL));
    clock_ms = 1020;
    assert(callbacks.data_cb((const uint8_t *)frame + 2, length - 2, NULL));
    clock_ms = 1600;
    assert(home_usb_poll(&message, &attached, &received_ms) && attached);
    assert(message.type == HL_HELLO && message.v[0] == 123 && received_ms == 1020);

    // Disconnect discards queued messages and delays re-opening by a second.
    assert(callbacks.data_cb((const uint8_t *)frame, length, NULL));
    const cdc_acm_host_dev_event_data_t disconnected = {.type=CDC_ACM_HOST_DEVICE_DISCONNECTED};
    callbacks.event_cb(&disconnected, NULL);
    clock_ms = 1700;
    assert(!home_usb_poll(&message, &attached, &received_ms) && !attached && closes == 1);
    assert(queue.count == 0 && !home_usb_send(&hello));
    clock_ms = 2699;
    assert(!home_usb_poll(&message, &attached, &received_ms) && opens == 2);

    // Neither failed baud/format setup nor failed DTR/RTS setup may report attachment.
    clock_ms = 2700;
    coding_result = ESP_FAIL;
    assert(!home_usb_poll(&message, &attached, &received_ms) && !attached);
    assert(closes == 2 && control_calls == 1);
    clock_ms = 3700;
    coding_result = ESP_OK;
    control_result = ESP_FAIL;
    assert(!home_usb_poll(&message, &attached, &received_ms) && !attached);
    assert(closes == 3 && control_calls == 2);
    clock_ms = 4700;
    control_result = ESP_OK;
    assert(!home_usb_poll(&message, &attached, &received_ms) && attached);

    // A failed transfer also tears down the link before any queued frame can be consumed.
    tx_result = ESP_FAIL;
    assert(!home_usb_send(&hello));
    assert(!home_usb_poll(&message, &attached, &received_ms) && !attached && closes == 4);
    puts("PASS: CH340G PID/115200/8N1, RX timestamps, disconnect/retry, setup and TX failures (host shims only)");
    return 0;
}
