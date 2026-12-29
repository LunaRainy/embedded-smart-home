// SPDX-License-Identifier: MIT
#pragma once
#include "home_core.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void board_init(void);
uint32_t board_millis(void);
bool board_uart_read(char *byte);
bool board_uart_lost_bytes(void);
void board_uart_write(const char *bytes, size_t length);
bool board_i2c_write(uint8_t address, const uint8_t *bytes, size_t length);
bool board_i2c_read(uint8_t address, uint8_t *bytes, size_t length);
void board_outputs(bool light_on, bool fan_on);
typedef struct {
    uint64_t cycle_ms, phase_ms;
    bool started, waiting, light_started, climate_started;
} board_sensors_t;

// Poll from the cooperative loop. True means one complete cycle, including faults.
bool board_sensors_poll(board_sensors_t *bus, uint64_t now, home_sample_t *sample);
