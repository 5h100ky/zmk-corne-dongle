/*
 * Copyright (c) 2024 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 *
 * Datetime widget – displays current date and time on the dongle display.
 *
 * RTC priority (first available wins):
 *   1. DS3231 via Zephyr counter driver  (CONFIG_DONGLE_SCREEN_RTC_DS3231)
 *      Zephyr 3.5 has no RTC API driver for DS3231; the counter driver is
 *      used instead.  counter_get_value() returns a Unix timestamp.  Time
 *      writes for auto-sync use direct I2C to the DS3231.
 *   2. PCF8563 via Zephyr RTC API        (CONFIG_DONGLE_SCREEN_RTC_PCF8563)
 *   3. Fallback: firmware build timestamp + elapsed k_uptime (no RTC needed)
 *
 * Auto-sync: on first access, if DS3231 year < 2024 (power-loss / fresh
 * module / dead battery), the DS3231 is set to the firmware build timestamp.
 *
 * Update rate: 1 second (LVGL timer).
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/rtc.h>
#include <zephyr/settings/settings.h>
#include <lvgl.h>
#include <stdio.h>
#include <string.h>

#include "datetime_status.h"

/* ── RTC driver selection ───────────────────────────────────────────────── */

#if IS_ENABLED(CONFIG_DONGLE_SCREEN_RTC_DS3231)
/*
 * DS3231: Zephyr 3.5 counter driver (no RTC API driver available).
 * Reading  → counter_get_value() returns Unix timestamp (uint32_t).
 * Writing  → direct I2C write to registers 0x00-0x06 (BCD format).
 */
#include <zephyr/drivers/counter.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/timeutil.h>
#include <time.h>

static const struct device *const rtc_dev = DEVICE_DT_GET(DT_NODELABEL(ds3231));
static const struct i2c_dt_spec   ds3231_i2c =
    I2C_DT_SPEC_GET(DT_NODELABEL(ds3231));

#define HAVE_RTC_DRIVER 1

/* BCD encoding for DS3231 registers.  Input must be in [0, 99]. */
static inline uint8_t ds3231_bin2bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

/**
 * zmk_ds3231_write_unix - write a UTC Unix timestamp to DS3231 time registers.
 *
 * Writes registers 0x00-0x06 via direct I2C.  Accuracy is ±1 second because
 * we do not wait for a second boundary (no ISW/INT GPIO wired).
 *
 * Called from:
 *   • auto-sync path in datetime_timer_cb() when DS3231 year < 2024
 *
 * Returns 0 on success, negative errno on I2C error.
 */
int zmk_ds3231_write_unix(time_t unix_ts)
{
    struct tm gmt;

    gmtime_r(&unix_ts, &gmt);

    /*
     * DS3231 time register layout (all BCD, 8 bytes total including addr):
     *   buf[0] = 0x00  – register address (seconds)
     *   buf[1] = sec   0x00-0x59
     *   buf[2] = min   0x00-0x59
     *   buf[3] = hour  0x00-0x23  (24-h mode, bits[6:5] clear)
     *   buf[4] = dow   1-7        (raw, not BCD)
     *   buf[5] = date  0x01-0x31
     *   buf[6] = month 0x01-0x12 | 0x80 (century bit) for year >= 2000
     *   buf[7] = year  0x00-0x99  (last two digits of year within century)
     */
    uint8_t buf[8];
    buf[0] = 0x00;
    buf[1] = ds3231_bin2bcd((uint8_t)gmt.tm_sec);
    buf[2] = ds3231_bin2bcd((uint8_t)gmt.tm_min);
    buf[3] = ds3231_bin2bcd((uint8_t)gmt.tm_hour);
    buf[4] = (uint8_t)(gmt.tm_wday + 1); /* 1=Sun … 7=Sat */
    buf[5] = ds3231_bin2bcd((uint8_t)gmt.tm_mday);

    int year = gmt.tm_year; /* years since 1900 */
    uint8_t mon_bcd = ds3231_bin2bcd((uint8_t)(gmt.tm_mon + 1));
    if (year >= 100) {
        mon_bcd |= 0x80; /* century bit: set for 2000-2099 */
        year -= 100;
    }
    buf[6] = mon_bcd;
    buf[7] = ds3231_bin2bcd((uint8_t)year);

    return i2c_write_dt(&ds3231_i2c, buf, sizeof(buf));
}

#elif IS_ENABLED(CONFIG_DONGLE_SCREEN_RTC_PCF8563)
/* PCF8563: full RTC API is available in Zephyr 3.5 */
#include <time.h>
static const struct device *const rtc_dev = DEVICE_DT_GET(DT_NODELABEL(pcf8563));
#define HAVE_RTC_DRIVER 2

#else
#define HAVE_RTC_DRIVER 0
#endif /* CONFIG_DONGLE_SCREEN_RTC_DS3231 */

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

/* ── Module state ───────────────────────────────────────────────────────── */

static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);
static lv_timer_t *datetime_update_timer;

/*
 * Runtime UTC offset in minutes (east of UTC).
 * Initialised at boot from the build-host timezone detected by CMake at
 * compile time (DONGLE_SCREEN_BUILD_UTC_OFFSET_MINUTES).  When building
 * on GitHub Actions the host is always UTC so the value is 0.
 * If the CMake detection was not performed, the
 * Kconfig default (CONFIG_DONGLE_SCREEN_UTC_OFFSET_MINUTES) is used.
 * Atomic so it can be written from the USB RX work queue and read from
 * the LVGL timer callback without a mutex.
 */
#ifdef DONGLE_SCREEN_BUILD_UTC_OFFSET_MINUTES
static atomic_t g_utc_offset_minutes = ATOMIC_INIT(DONGLE_SCREEN_BUILD_UTC_OFFSET_MINUTES);
#else
static atomic_t g_utc_offset_minutes = ATOMIC_INIT(CONFIG_DONGLE_SCREEN_UTC_OFFSET_MINUTES);
#endif

void zmk_datetime_set_utc_offset(int16_t minutes)
{
    atomic_set(&g_utc_offset_minutes, (atomic_val_t)minutes);
    LOG_INF("datetime: UTC offset set to %d min", (int)minutes);
    /* Persist the new offset so it survives power cycles */
    settings_save_one("datetime/utc_offset", &minutes, sizeof(minutes));
}

int16_t zmk_datetime_get_utc_offset(void)
{
    return (int16_t)atomic_get(&g_utc_offset_minutes);
}

#if IS_ENABLED(CONFIG_DONGLE_SCREEN_RTC_PCF8563)
/**
 * zmk_pcf8563_write_unix - write a UTC Unix timestamp to the PCF8563 RTC.
 *
 * The PCF8563 stores local time directly (datetime_timer_cb reads it back
 * without applying a UTC offset).  This function converts the received UTC
 * timestamp to local time using the currently active UTC offset, then writes
 * it via rtc_set_time().
 */
int zmk_pcf8563_write_unix(time_t unix_ts)
{
    time_t local_ts = unix_ts + (time_t)atomic_get(&g_utc_offset_minutes) * 60;
    struct tm lt;

    gmtime_r(&local_ts, &lt);

    struct rtc_time t = {
        .tm_sec  = lt.tm_sec,
        .tm_min  = lt.tm_min,
        .tm_hour = lt.tm_hour,
        .tm_mday = lt.tm_mday,
        .tm_mon  = lt.tm_mon,
        .tm_year = lt.tm_year,
        .tm_wday = lt.tm_wday,
        .tm_yday = 0,   /* not used by PCF8563 driver */
        .tm_nsec = 0,
    };
    return rtc_set_time(rtc_dev, &t);
}
#endif /* CONFIG_DONGLE_SCREEN_RTC_PCF8563 */

/* ── Settings persistence for UTC offset ───────────────────────────────── */

static int utc_offset_settings_set(const char *key, size_t len,
                                    settings_read_cb read_cb, void *cb_arg)
{
    const char *next;

    if (settings_name_steq(key, "utc_offset", &next) && !next) {
        int16_t val;

        if (len != sizeof(val)) {
            return -EINVAL;
        }
        int rc = read_cb(cb_arg, &val, sizeof(val));
        if (rc == sizeof(val)) {
            atomic_set(&g_utc_offset_minutes, (atomic_val_t)val);
            LOG_INF("datetime: restored UTC offset %d min from settings", (int)val);
        }
        return (rc == sizeof(val)) ? 0 : rc;
    }
    return -ENOENT;
}

SETTINGS_STATIC_HANDLER_DEFINE(dongle_datetime, "datetime", NULL,
                                utc_offset_settings_set, NULL, NULL);

/* ── Day-of-week abbreviations (0 = Sunday) ────────────────────────────── */
static const char *const day_names[7] = {
    "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"
};

/* ──────────────────────────── Build-timestamp helpers ──────────────────── */

/* Parses __DATE__ / __TIME__ compiler macros into a struct rtc_time.
 * __DATE__: "Mmm [D]D YYYY"   e.g. "Apr  9 2026" or "Apr 10 2026"
 * __TIME__: "HH:MM:SS"        e.g. "08:43:48"
 * tm_wday is set to 0 (unknown) since it cannot be derived from date alone. */
static void parse_build_timestamp(struct rtc_time *t)
{
    static const char * const months[12] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };

    const char *d  = __DATE__;
    const char *ti = __TIME__;

    memset(t, 0, sizeof(*t));

    /* Month */
    t->tm_mon = 0;
    for (int i = 0; i < 12; i++) {
        if (strncmp(d, months[i], 3) == 0) {
            t->tm_mon = i;
            break;
        }
    }

    /* Day: chars 4–5, space-padded for single-digit days */
    t->tm_mday = (d[4] == ' ') ? (d[5] - '0')
                                : ((d[4] - '0') * 10 + (d[5] - '0'));

    /* Year: chars 7–10, e.g. "2026" */
    t->tm_year = ((d[7] - '0') * 1000
                + (d[8] - '0') * 100
                + (d[9] - '0') * 10
                + (d[10] - '0')) - 1900;

    /* Time: "HH:MM:SS" */
    t->tm_hour = (ti[0] - '0') * 10 + (ti[1] - '0');
    t->tm_min  = (ti[3] - '0') * 10 + (ti[4] - '0');
    t->tm_sec  = (ti[6] - '0') * 10 + (ti[7] - '0');

    t->tm_wday = 0; /* unknown without full calendar calculation */
}

/* Cached build timestamp (parsed once at first use) */
static struct rtc_time g_build_ts;
static bool            g_build_ts_ready = false;

static const struct rtc_time *build_timestamp(void)
{
    if (!g_build_ts_ready) {
        parse_build_timestamp(&g_build_ts);
        g_build_ts_ready = true;
    }
    return &g_build_ts;
}

/* Fallback: build timestamp + elapsed uptime (seconds precision).
 * Day overflow is propagated into tm_mday for display; month/year rollover
 * is intentionally omitted to keep the implementation simple. */
static void compute_uptime_time(struct rtc_time *out)
{
    const struct rtc_time *b = build_timestamp();
    *out = *b;

    int64_t up_s = k_uptime_get() / 1000;

    int32_t s = out->tm_sec  + (int32_t)(up_s % 60); up_s /= 60;
    int32_t m = out->tm_min  + (int32_t)(up_s % 60); up_s /= 60;
    int32_t h = out->tm_hour + (int32_t)(up_s % 24); up_s /= 24;

    out->tm_sec  = s % 60; m += s / 60;
    out->tm_min  = m % 60; h += m / 60;
    out->tm_hour = h % 24;
    out->tm_mday += (int32_t)up_s + h / 24; /* best-effort, ignores month boundary */
    out->tm_wday  = -1;                      /* unknown */
}

/* ──────────────────────────── LVGL timer callback ──────────────────────── */

static void datetime_timer_cb(lv_timer_t *timer)
{
    ARG_UNUSED(timer);

    struct rtc_time t;
    bool            have_time = false;
    bool            rtc_error = false; /* DS3231/RTC not connected or unreadable */

#if HAVE_RTC_DRIVER == 1
    /*
     * DS3231 via Zephyr counter driver.
     * counter_get_value() reads time registers via I2C and returns a
     * Unix timestamp (seconds since 1970-01-01 UTC) as uint32_t.
     */
    if (!device_is_ready(rtc_dev)) {
        LOG_WRN("datetime: DS3231 not ready (not connected?)");
        rtc_error = true;
    } else {
        uint32_t unix_ts = 0;
        int ret = counter_get_value(rtc_dev, &unix_ts);

        if (ret != 0) {
            LOG_WRN("datetime: DS3231 counter_get_value failed (%d)", ret);
            rtc_error = true;
        } else if (unix_ts > 0) {
            time_t utc_ts   = (time_t)unix_ts;
            time_t local_ts = utc_ts + (time_t)atomic_get(&g_utc_offset_minutes) * 60;
            struct tm gmt_utc;
            struct tm gmt_local;

            /* Use UTC for validity check; use local time for display. */
            if (gmtime_r(&utc_ts, &gmt_utc) != NULL &&
                gmtime_r(&local_ts, &gmt_local) != NULL) {
                struct tm *gmt = &gmt_utc; /* alias for validity check */
                if (gmt->tm_year + 1900 < 2024 ||
                    gmt->tm_year > build_timestamp()->tm_year + 30) {
                    /*
                     * DS3231 has no valid time: year is either too old
                     * (fresh module / dead battery / never set) or
                     * unreasonably far in the future (corrupted write).
                     * Initialise to the firmware build timestamp so that
                     * the display shows something sensible.
                     */
                    const struct rtc_time *b = build_timestamp();
                    struct tm bt = {
                        .tm_sec  = b->tm_sec,
                        .tm_min  = b->tm_min,
                        .tm_hour = b->tm_hour,
                        .tm_mday = b->tm_mday,
                        .tm_mon  = b->tm_mon,
                        .tm_year = b->tm_year,
                        .tm_wday = b->tm_wday,
                    };
                    time_t build_ts = timeutil_timegm(&bt);
                    int write_ret = zmk_ds3231_write_unix(build_ts);

                    if (write_ret == 0) {
                        LOG_INF("datetime: DS3231 year out of range (%d), set to build timestamp",
                                gmt->tm_year + 1900);
                    } else {
                        LOG_WRN("datetime: DS3231 auto-sync failed (%d)", write_ret);
                    }
                    /* Display the build timestamp for this tick */
                    t = *b;
                } else {
                    /* Valid DS3231 time – convert local struct tm → struct rtc_time */
                    t.tm_sec  = gmt_local.tm_sec;
                    t.tm_min  = gmt_local.tm_min;
                    t.tm_hour = gmt_local.tm_hour;
                    t.tm_mday = gmt_local.tm_mday;
                    t.tm_mon  = gmt_local.tm_mon;
                    t.tm_year = gmt_local.tm_year;
                    t.tm_wday = gmt_local.tm_wday;
                    t.tm_nsec = 0;
                }
                have_time = true;
            }
        }
    }

#elif HAVE_RTC_DRIVER == 2
    /* PCF8563 via Zephyr RTC API */
    if (!device_is_ready(rtc_dev)) {
        LOG_WRN("datetime: RTC device not ready (not connected?)");
        rtc_error = true;
    } else {
        int ret = rtc_get_time(rtc_dev, &t);
        if (ret == -ENODATA) {
            /*
             * VL (Voltage Low) flag is set: the PCF8563 oscillator has stopped
             * or the battery has never supplied power, so the stored time is
             * unreliable.  Initialise the RTC to the firmware build timestamp
             * and continue – this is not a wiring error.
             */
            t = *build_timestamp();
            int sr = rtc_set_time(rtc_dev, &t);
            if (sr == 0) {
                LOG_INF("datetime: PCF8563 VL flag set, initialised to build timestamp");
            } else {
                LOG_WRN("datetime: PCF8563 rtc_set_time failed (%d)", sr);
            }
            have_time = true;
        } else if (ret != 0) {
            LOG_WRN("datetime: rtc_get_time failed (%d)", ret);
            rtc_error = true;
        } else {
            /* Auto-sync: reset RTC to build timestamp if year looks invalid */
            if ((t.tm_year + 1900) < 2024 ||
                t.tm_year > build_timestamp()->tm_year + 30) {
                int bad_year = t.tm_year + 1900;
                t = *build_timestamp();
                int sr = rtc_set_time(rtc_dev, &t);
                if (sr == 0) {
                    LOG_INF("datetime: RTC year out of range (%d), initialised to build timestamp",
                            bad_year);
                } else {
                    LOG_WRN("datetime: RTC set failed (%d)", sr);
                }
            }
            have_time = true;
        }
    }
#endif /* HAVE_RTC_DRIVER */

    if (!have_time) {
        compute_uptime_time(&t);
    }

    /* ── Format strings ── */
    char datetime_buf[64]; /* "DDD YYYY-MM-DD HH:MM\0" or error string */

    if (rtc_error) {
        /* RTC is configured but not responding – show a clear error */
#if HAVE_RTC_DRIVER == 1
        snprintf(datetime_buf, sizeof(datetime_buf), "DS3231 N/C");
#elif HAVE_RTC_DRIVER == 2
        snprintf(datetime_buf, sizeof(datetime_buf), "PCF8563 N/C");
#else
        snprintf(datetime_buf, sizeof(datetime_buf), "RTC N/C");
#endif
    } else {
        if (t.tm_wday >= 0 && t.tm_wday < 7) {
            snprintf(datetime_buf, sizeof(datetime_buf), "%s %04d-%02d-%02d %02d:%02d",
                     day_names[t.tm_wday],
                     t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                     t.tm_hour, t.tm_min);
        } else {
            snprintf(datetime_buf, sizeof(datetime_buf), "%04d-%02d-%02d %02d:%02d",
                     t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                     t.tm_hour, t.tm_min);
        }
    }

    /* ── Push to all widget instances ── */
    struct zmk_widget_datetime_status *widget;
    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) {
        lv_label_set_text(widget->date_label, datetime_buf);
    }
}

/* ──────────────────────────── Public API ───────────────────────────────── */

int zmk_widget_datetime_status_init(struct zmk_widget_datetime_status *widget,
                                     lv_obj_t *parent)
{
    /* Container: transparent, no border, no padding */
    widget->obj = lv_obj_create(parent);
    lv_obj_set_size(widget->obj, 220, 30);
    lv_obj_set_style_bg_opa(widget->obj, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(widget->obj, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(widget->obj, 0, LV_PART_MAIN);
    lv_obj_clear_flag(widget->obj, LV_OBJ_FLAG_SCROLLABLE);

    /* Single combined label: "DDD YYYY-MM-DD HH:MM" */
    widget->date_label = lv_label_create(widget->obj);
    lv_obj_set_style_text_color(widget->date_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(widget->date_label, &lv_font_unscii_8, 0);
    lv_obj_align(widget->date_label, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_text(widget->date_label, "--- ---------- --:--");

    /* Start the 1-second refresh timer (shared across instances) */
    if (sys_slist_is_empty(&widgets)) {
        datetime_update_timer = lv_timer_create(datetime_timer_cb, 1000, NULL);
        /* Run immediately so the display is populated before the first second */
        lv_timer_ready(datetime_update_timer);
    }

    sys_slist_append(&widgets, &widget->node);

    return 0;
}

lv_obj_t *zmk_widget_datetime_status_obj(struct zmk_widget_datetime_status *widget)
{
    return widget->obj;
}
