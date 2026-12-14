/*
 * Copyright (c) 2024 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 *
 * Date / time widget for the dongle display.
 *
 * Reads the current time from a DS3231 real-time clock via the Zephyr counter
 * driver (CONFIG_DONGLE_SCREEN_RTC_DS3231), or from a PCF8563 via the Zephyr
 * RTC API (CONFIG_DONGLE_SCREEN_RTC_PCF8563).  When no RTC driver is
 * configured, or when the device is not ready, it falls back to displaying
 * the firmware build timestamp plus elapsed uptime.
 *
 * Layout inside the widget container (220 × 30 px):
 *   single line – "DDD YYYY-MM-DD HH:MM"  (lv_font_unscii_8)
 *
 * Wiring note (DS3231, "DS3231 for PI" module):
 *   SDA → D0  (P0.17 on nice!nano v2)
 *   SCL → D1  (P0.20 on nice!nano v2)
 *   I2C address: 0x68
 */

#pragma once

#include <lvgl.h>
#include <zephyr/kernel.h>

struct zmk_widget_datetime_status {
    lv_obj_t   *obj;
    lv_obj_t   *date_label;
    sys_snode_t node;
};

int       zmk_widget_datetime_status_init(struct zmk_widget_datetime_status *widget,
                                          lv_obj_t *parent);
lv_obj_t *zmk_widget_datetime_status_obj(struct zmk_widget_datetime_status *widget);

/**
 * zmk_datetime_set_utc_offset - set the UTC offset used for display.
 *
 * The offset is stored at runtime and applied in datetime_timer_cb().
 *
 * @param minutes  Signed minutes east of UTC (e.g. +540 for KST, -300 for EST).
 */
void zmk_datetime_set_utc_offset(int16_t minutes);

/**
 * zmk_datetime_get_utc_offset - return the current UTC offset in minutes.
 *
 */
int16_t zmk_datetime_get_utc_offset(void);

#if IS_ENABLED(CONFIG_DONGLE_SCREEN_RTC_DS3231)
#include <time.h>
/**
 * zmk_ds3231_write_unix - write a UTC Unix timestamp to the DS3231 RTC.
 *
 * Used by datetime_status.c for auto-sync (year < 2024 case).
 *
 * Returns 0 on success, negative errno on I2C error.
 */
int zmk_ds3231_write_unix(time_t unix_ts);
#endif /* CONFIG_DONGLE_SCREEN_RTC_DS3231 */

#if IS_ENABLED(CONFIG_DONGLE_SCREEN_RTC_PCF8563)
#include <time.h>
/**
 * zmk_pcf8563_write_unix - write a UTC Unix timestamp to the PCF8563 RTC.
 *
 * Converts the UTC timestamp to local time (using the active UTC offset set
 * via zmk_datetime_set_utc_offset), then writes it to the PCF8563 via the
 * Zephyr RTC API.  The PCF8563 stores local time directly (no UTC offset
 * is applied when reading back in datetime_timer_cb).
 *
 * Returns 0 on success, negative errno on RTC error.
 */
int zmk_pcf8563_write_unix(time_t unix_ts);
#endif /* CONFIG_DONGLE_SCREEN_RTC_PCF8563 */
