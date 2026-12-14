/*
 * Copyright (c) 2024 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <lvgl.h>
#include <zephyr/kernel.h>

/* Height of the battery widget container (px).
 * Used by custom_status_screen.c to position widgets above the battery. */
#define BATTERY_WIDGET_H 65

struct zmk_widget_dongle_battery_status {
    sys_snode_t node;
    lv_obj_t *obj;
};

int zmk_widget_dongle_battery_status_init(struct zmk_widget_dongle_battery_status *widget, lv_obj_t *parent);
lv_obj_t *zmk_widget_dongle_battery_status_obj(struct zmk_widget_dongle_battery_status *widget);
