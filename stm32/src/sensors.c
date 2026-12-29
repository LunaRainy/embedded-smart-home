// SPDX-License-Identifier: MIT
#include "board.h"

// Start both one-shot conversions without holding the CPU during conversion.
// Leave margin beyond 180 ms (BH1750) and 15 ms (SHT3x), even at a tick edge.
bool board_sensors_poll(board_sensors_t *bus, uint64_t now, home_sample_t *sample)
{
    if (!bus->waiting) {
        if (bus->started && now - bus->cycle_ms < 1000u) return false;
        bus->started = bus->waiting = true;
        bus->cycle_ms = now;
        const uint32_t raw_start = board_millis();
        const uint8_t power = 0x01, measure = 0x20;
        const uint8_t sht[] = {0x24, 0x00};
        bus->light_started = board_i2c_write(0x23, &power, 1) &&
                             board_i2c_write(0x23, &measure, 1);
        bus->climate_started = board_i2c_write(0x44, sht, sizeof(sht));
        // Account for bus recovery and bounded clock stretching during writes.
        bus->phase_ms = now + (uint32_t)(board_millis() - raw_start);
        return false;
    }
    if (now < bus->phase_ms + 185u) return false;
    bus->waiting = false;
    // The oldest measurement began at cycle start, never re-date a late read.
    *sample = (home_sample_t){.timestamp_ms = bus->cycle_ms};
    uint8_t sht[6], bh[2];
    if (bus->climate_started && board_i2c_read(0x44, sht, sizeof(sht)) &&
        home_sht_decode(sht, &sample->temperature_c, &sample->humidity_pct))
        sample->temperature_valid = sample->humidity_valid = true;
    if (bus->light_started && board_i2c_read(0x23, bh, sizeof(bh))) {
        sample->illuminance_lux = ((unsigned)bh[0] * 256u + bh[1]) / 1.2f;
        sample->light_valid = true;
    }
    return true;
}
