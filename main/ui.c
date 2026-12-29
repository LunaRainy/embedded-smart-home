// SPDX-License-Identifier: MIT
#include "sdkconfig.h"
#include "ui.h"
#if CONFIG_HOME_UI
#include "bsp/esp-bsp.h"
#include "home_service.h"
#include "home_network.h"
#include "dashboard.h"

static void refresh(lv_timer_t *timer)
{
    (void)timer;
    home_snapshot_t view;
    home_network_state_t net;
    home_snapshot(&view);
    home_network_snapshot(&net);
    dashboard_update(&view, &net);
}
#endif
esp_err_t home_ui_start(void)
{
#if CONFIG_HOME_UI
    // BSP 1.0.1 defaults to two 160 kB internal DMA draw buffers. RGB
    // partial flush copies this small PSRAM draw buffer to the panel's
    // own framebuffer, leaving internal memory available for USB/networking.
    const bsp_display_cfg_t display_cfg = {
        .lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG(),
        .buffer_size = BSP_LCD_H_RES * 40,
        .double_buffer = false,
        .flags = {.buff_dma = false, .buff_spiram = true, .sw_rotate = false},
    };
    if (!bsp_display_start_with_config(&display_cfg)) return ESP_FAIL;
    if (!bsp_display_lock(3000)) return ESP_ERR_TIMEOUT;
    dashboard_create(lv_screen_active());
    refresh(NULL);
    if (!lv_timer_create(refresh, 250, NULL)) {
        bsp_display_unlock();
        return ESP_ERR_NO_MEM;
    }
    bsp_display_unlock();
    // This BSP has no software brightness control; that is not an LCD fault.
    esp_err_t err = bsp_display_backlight_on();
    return err == ESP_ERR_NOT_SUPPORTED ? ESP_OK : err;
#else
    return ESP_OK;
#endif
}
