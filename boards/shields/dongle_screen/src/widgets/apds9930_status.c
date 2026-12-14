/*
 * Copyright (c) 2024 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 *
 * Debug widget: displays the raw lux reading from the APDS-9930 ambient
 * light sensor in the bottom-left corner of the dongle display.
 *
 * Useful for verifying that the sensor is connected and responding:
 *   "ALS: ..."      - not yet fetched (first read in progress)
 *   "ALS: 42 lx"    - sensor working, current lux value
 *   "ALS: ERR(-5)"  - sensor fetch failed (I2C error, not ready, …)
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <lvgl.h>
#include <stdio.h>

#include "apds9930_status.h"
#include "../brightness.h"

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);
static lv_timer_t *apds9930_update_timer;

static void apds9930_timer_cb(lv_timer_t *timer)
{
    ARG_UNUSED(timer);

    char buf[20];
    int32_t lux = -1;
    int rc = brightness_get_als_reading(&lux);

    if (rc == -EAGAIN) {
        snprintf(buf, sizeof(buf), "ALS: ...");
    } else if (rc == -ENODEV) {
        snprintf(buf, sizeof(buf), "ALS: N/A");
    } else if (rc != 0) {
        /* Show last known value (if any) with '?' to indicate stale/error */
        if (lux >= 0) {
            snprintf(buf, sizeof(buf), "ALS: %d lx?", (int)lux);
        } else {
            snprintf(buf, sizeof(buf), "ALS: ERR(%d)", rc);
        }
    } else {
        snprintf(buf, sizeof(buf), "ALS: %d lx", (int)lux);
    }

    struct zmk_widget_apds9930_status *widget;
    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) {
        lv_label_set_text(widget->label, buf);
    }
}

int zmk_widget_apds9930_status_init(struct zmk_widget_apds9930_status *widget, lv_obj_t *parent)
{
    widget->obj = lv_obj_create(parent);
    lv_obj_set_size(widget->obj, 160, 25);
    lv_obj_set_style_bg_opa(widget->obj, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(widget->obj, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(widget->obj, 0, LV_PART_MAIN);
    lv_obj_clear_flag(widget->obj, LV_OBJ_FLAG_SCROLLABLE);

    widget->label = lv_label_create(widget->obj);
    lv_obj_set_style_text_color(widget->label, lv_color_white(), 0);
    lv_obj_align(widget->label, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_text(widget->label, "ALS: ...");

    if (sys_slist_is_empty(&widgets)) {
        apds9930_update_timer = lv_timer_create(apds9930_timer_cb, 1000, NULL);
    }

    sys_slist_append(&widgets, &widget->node);

    return 0;
}

lv_obj_t *zmk_widget_apds9930_status_obj(struct zmk_widget_apds9930_status *widget)
{
    return widget->obj;
}
