// SPDX-License-Identifier: MIT
#pragma once
#include "lvgl.h"
#include "home_model.h"

// One 800 x 480 Korvo screen. All calls run under the LVGL lock.
void dashboard_create(lv_obj_t *screen);
void dashboard_update(const home_snapshot_t *view, const home_network_state_t *net);
