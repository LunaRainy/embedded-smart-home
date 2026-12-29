// SPDX-License-Identifier: MIT
#include "board.h"
#include "stm32_controller.h"
#include "home_remote.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint32_t ticks;
static unsigned writes, reads;
static bool bad_crc, no_light, no_climate, read_error;
uint32_t board_millis(void) { return ticks; }

bool board_i2c_write(uint8_t addr, const uint8_t *p, size_t n)
{
    ++writes;
    ++ticks; // Simulate real time spent on I2C.
    if (addr == 0x44) {
        assert(n == 2 && p[0] == 0x24 && p[1] == 0);
        return !no_climate;
    }
    assert(addr == 0x23 && n == 1 && (p[0] == 1 || p[0] == 0x20));
    return !no_light;
}

bool board_i2c_read(uint8_t addr, uint8_t *p, size_t n)
{
    ++reads;
    if (addr == 0x44) {
        assert(n == 6 && !no_climate);
        uint8_t data[] = {0x66, 0x66, 0, 0x80, 0, 0};
        data[2] = home_sht_crc(data, 2);
        data[5] = home_sht_crc(data + 3, 2) ^ bad_crc;
        memcpy(p, data, n);
    } else {
        assert(addr == 0x23 && !no_light && n == 2);
        p[0] = 0; p[1] = 60;
    }
    return !read_error;
}

static hl_message_t wire(hl_message_t *m)
{
    char buf[HL_FRAME_MAX + 1];
    size_t n = hl_encode(m, buf, sizeof(buf));
    hl_parser_t parser;
    hl_parser_init(&parser);
    hl_message_t decoded;
    assert(n);
    for (size_t i = 0; i < n; ++i)
        assert(hl_parser_feed(&parser, buf[i], ticks, &decoded) == (i + 1 == n));
    return decoded;
}

int main(void)
{
    board_sensors_t bus = {0};
    stm32_controller_t stm;
    sc_init(&stm, 3);
    home_remote_t esp;
    home_remote_init(&esp, NULL);
    home_remote_attach(&esp, 42, 0);
    home_sample_t sample;
    hl_message_t tx, rx;
    uint64_t start = UINT32_MAX - 1u;
    for (unsigned i = 0; i < 6; ++i, start += 1000) {
        bad_crc = i == 1;
        no_light = i == 2;
        no_climate = i == 3;
        read_error = i == 4;
        ticks = (uint32_t)start;
        reads = writes = 0;
        assert(!board_sensors_poll(&bus, start, &sample));
        assert(writes == (no_light ? 2u : 3u));
        // Handshake, config and heartbeat can finish during the conversion.
        for (unsigned j = 0; j < (i ? 1u : 2u); ++j) {
            uint32_t now = i * 1000 + 20 + j;
            assert(home_remote_poll(&esp, now, &tx));
            tx = wire(&tx);
            assert(sc_receive(&stm, &tx, start + 20 + j, &rx));
            rx = wire(&rx);
            home_remote_receive(&esp, &rx, now);
        }
        assert(esp.synced && !esp.pending);
        assert(!board_sensors_poll(&bus, start + 184 + writes, &sample) && !reads);
        assert(board_sensors_poll(&bus, start + 190, &sample));
        assert(sample.timestamp_ms == start && reads == 2u - no_light - no_climate);
        assert(!board_sensors_poll(&bus, start + 999, &sample));
        sc_sample(&stm, &sample, 2);
        sc_status(&stm, start + 190, 0, 0, &rx);
        rx = wire(&rx);
        home_remote_receive(&esp, &rx, i * 1000 + 190);
        home_state_t state;
        bool online, stale;
        home_remote_view(&esp, i * 1000 + 200, &state, &online, &stale);
        assert(online && !stale && esp.source == 2 && esp.sample_age == 190);
        assert(state.temperature_fault == (bad_crc || no_climate || read_error));
        assert(state.humidity_fault == state.temperature_fault);
        assert(state.light_fault == (no_light || read_error));
        if (!state.temperature_fault)
            assert(state.sample.temperature_c == 25 && state.sample.humidity_pct == 50);
        if (!state.light_fault) assert(state.sample.illuminance_lux == 50);
        assert(state.light_on == !state.light_fault && !state.fan_on);
    }
    puts("PASS: I2C fixture -> stage 3 -> H1 -> Korvo, CRC/NACK/read failure, recovery, rollover");
}
