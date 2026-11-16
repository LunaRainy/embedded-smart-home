// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
typedef struct mock_queue *QueueHandle_t;
QueueHandle_t xQueueCreate(unsigned count, unsigned item_size);
int xQueueSend(QueueHandle_t queue, const void *item, unsigned timeout);
int xQueueReceive(QueueHandle_t queue, void *item, unsigned timeout);
int xQueueReset(QueueHandle_t queue);
