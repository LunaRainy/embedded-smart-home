// SPDX-License-Identifier: MIT
// Headless LVGL, using the same RGB565 partial-buffer size as the Korvo BSP.
#include "dashboard.h"
#include "home_service.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint16_t frame[480][800], buffer[40][800];
static home_request_t submitted;
static int submissions;
static lv_point_t point;
static bool pressed;

bool home_submit(const home_request_t *r)
{
    submitted = *r;
    ++submissions;
    return true;
}

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    size_t n = (size_t)lv_area_get_width(area) * 2;
    for (int y = area->y1; y <= area->y2; ++y) {
        memcpy(&frame[y][area->x1], pixels, n);
        pixels += n;
    }
    lv_display_flush_ready(display);
}

static void input(lv_indev_t *device, lv_indev_data_t *data)
{
    (void)device;
    data->point = point;
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void tap(int x, int y)
{
    point = (lv_point_t){x, y};
    pressed = true;
    lv_tick_inc(60); lv_timer_handler();
    pressed = false;
    lv_tick_inc(60); lv_timer_handler();
}

static void capture(const char *name)
{
    lv_tick_inc(100);
    lv_timer_handler();
    lv_refr_now(NULL);
    FILE *file = fopen(name, "wb");
    assert(file);
    assert(fwrite(frame, 1, sizeof(frame), file) == sizeof(frame));
    fclose(file);
}

int main(void)
{
    lv_init();
    lv_display_t *display = lv_display_create(800, 480);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, buffer, NULL, sizeof(buffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    lv_indev_t *touch = lv_indev_create();
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, input);
    dashboard_create(lv_screen_active());
    home_snapshot_t v = {.online=true,.synced=true,.outputs_known=true,.stage=3,.source=2,.sample_age_ms=284};
    home_network_state_t net = {.enabled=true,.wifi_configured=true,.mqtt_configured=true,.wifi=true,.mqtt=true,.ip="192.0.2.16"};
    v.link_age_ms = 94;
    strcpy(v.request_status, "STM32 ACK seq=28 result=0 (0=OK); no physical feedback");
    home_init(&v.state, NULL);
    v.state.temperature_fault = v.state.humidity_fault = v.state.light_fault = false;
    v.state.light_on = true;
    for (unsigned i = 0; i < 24; ++i) {
        v.uptime_ms = 1000 * i + 284;
        v.state.sample.temperature_c = 24 + 0.08f * i + 0.25f * sinf(i);
        v.state.sample.humidity_pct = 60 - i * 0.24f + sinf(i * 0.65f);
        v.state.sample.illuminance_lux = 68 + 9 * sinf(i * 0.55f) + i * 0.8f;
        dashboard_update(&v, &net);
    }
    capture("dashboard.raw");
    // A new measurement between second ticks must update the actual plot pixels.
    // Changing only light must leave the temperature and humidity plots intact.
    uint16_t plots[37][800];
    memcpy(plots, &frame[175], sizeof(plots));
    float previous = v.state.sample.illuminance_lux;
    v.state.sample.illuminance_lux = 2;
    v.uptime_ms += 250;
    dashboard_update(&v, &net);
    lv_refr_now(NULL);
    bool changed = false;
    for (unsigned y = 0; y < 37; ++y) {
        assert(!memcmp(plots[y], frame[175+y], 530 * sizeof(uint16_t)));
        changed |= memcmp(plots[y]+551, frame[175+y]+551, 214 * sizeof(uint16_t)) != 0;
    }
    if (!changed) { fputs("FAIL: same-second light plot was not updated\n", stderr); return 2; }
    v.state.sample.illuminance_lux = previous;
    dashboard_update(&v, &net);
    tap(578, 34);
    dashboard_update(&v, &net);
    capture("details.raw");
    tap(704, 34);
    tap(670, 364); assert(!submissions); // No fan in stage 3.
    tap(474, 364); assert(submissions == 1 && submitted.action == HOME_LIGHT_SET && !submitted.on);
    v.uptime_ms += 1000;
    dashboard_update(&v, &net);
    tap(705, 33);
    tap(710, 108);
    capture("settings.raw");
    tap(665, 435);
    assert(submissions == 2 && submitted.action == HOME_CONFIG && submitted.persist);
    assert(submitted.config.fan_on_c == 28.5f && submitted.config.fan_off_c == 26);
    v.uptime_ms += 1000;
    v.state.light_fault = true;
    v.state.light_on = false;
    dashboard_update(&v, &net);
    capture("fault.raw");
    v.online = v.synced = v.outputs_known = false;
    v.stage = v.source = 0;
    dashboard_update(&v, &net);
    capture("offline.raw");
    tap(480, 364); assert(submissions == 2);
    v.online = v.synced = v.outputs_known = true;
    v.source = 2; v.stage = 4;
    v.state.light_fault = false;
    dashboard_update(&v, &net);
    tap(705, 33);
    for (int i = 0; i < 4; ++i) tap(462, 108);
    tap(665, 435); assert(submissions == 2); // Equal thresholds cannot be applied.
    tap(710, 108);
    v.state.config.light_on_lux = 80; // Another client changed the configuration.
    dashboard_update(&v, &net);
    tap(665, 435); assert(submissions == 2);
    tap(710, 34);
    tap(670, 364); assert(submissions == 3 && submitted.action == HOME_FAN_SET && submitted.on);
    for (unsigned i = 0; i < 300; ++i) {
        v.uptime_ms += 1000;
        v.state.sample.illuminance_lux = i * 27.0f;
        v.state.temperature_fault = i % 7 == 0;
        v.pending = i % 13 == 0;
        dashboard_update(&v, &net);
        lv_tick_inc(1000); lv_timer_handler();
    }
    lv_mem_monitor_t stats;
    lv_mem_monitor(&stats);
    assert(stats.free_size > 4096);
    printf("PASS: LVGL pointer events, stage gate, output request, thresholds, disconnect. Free %lu bytes\n",
           (unsigned long)stats.free_size);
    return 0;
}
