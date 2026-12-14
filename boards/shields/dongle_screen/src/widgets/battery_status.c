/*
 * Copyright (c) 2024 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/bluetooth/services/bas.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/battery.h>
#include <zmk/split/central.h>
#include <zmk/display.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/event_manager.h>

#include "battery_status.h"
#include "../brightness.h"
#include <fonts.h>

#if IS_ENABLED(CONFIG_ZMK_DONGLE_DISPLAY_DONGLE_BATTERY)
    #define SOURCE_OFFSET 1
#else
    #define SOURCE_OFFSET 0
#endif

/* ── Arc gauge dimensions ────────────────────────────────────────────────── */
#define ARC_SIZE      50   /* outer diameter of each arc gauge (px)      */
#define ARC_THICKNESS  5   /* stroke width for both bg and indicator arcs */
#define ARC_COLOR_BG   0x333333  /* dark grey background arc             */

/* ── Arc background angle pair (270° sweep, gap at bottom) ──────────────── *
 * In LVGL-8 angles are clockwise from East (3 o'clock = 0°).              *
 *  135° ≈ 7:30 (lower-left)  →  clockwise through top →  45° ≈ 4:30      */
#define ARC_BG_START  135
#define ARC_BG_END     45

static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);

struct battery_state {
    uint8_t source;
    uint8_t level;
    bool usb_present;
};

struct battery_object {
    lv_obj_t *arc;            /* lv_arc gauge                            */
    lv_obj_t *label;          /* percentage label – child of arc object  */
    lv_obj_t *charging_label; /* lightning bolt – shown while USB power  */
};

static struct battery_object battery_objects[ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT + SOURCE_OFFSET];

/* Peripheral reconnection tracking.
 * ZMK sends battery events with level < 1 when peripherals disconnect. */
static int8_t last_battery_levels[ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT + SOURCE_OFFSET];

static void init_peripheral_tracking(void) {
    for (int i = 0; i < (ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT + SOURCE_OFFSET); i++) {
        last_battery_levels[i] = -1; /* -1 = never seen */
    }
}

static bool is_peripheral_reconnecting(uint8_t source, uint8_t new_level) {
    if (source >= (ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT + SOURCE_OFFSET)) {
        return false;
    }

    int8_t previous_level = last_battery_levels[source];
    bool reconnecting = (previous_level < 1) && (new_level >= 1);

    if (reconnecting) {
        LOG_INF("Peripheral %d reconnection: %d%% -> %d%% (was %s)",
                source, previous_level, new_level,
                previous_level == -1 ? "never seen" : "disconnected");
    }

    return reconnecting;
}

static void set_battery_symbol(lv_obj_t *widget, struct battery_state state) {
    if (state.source >= ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT + SOURCE_OFFSET) {
        return;
    }

    /* Reconnection detection */
    bool reconnecting = is_peripheral_reconnecting(state.source, state.level);
    last_battery_levels[state.source] = state.level;

    if (reconnecting) {
#if CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S > 0
        LOG_INF("Peripheral %d reconnected (battery: %d%%), requesting screen wake",
                state.source, state.level);
        brightness_wake_screen_on_reconnect();
#else
        LOG_INF("Peripheral %d reconnected (battery: %d%%)",
                state.source, state.level);
#endif
    }

    LOG_DBG("source: %d, level: %d, usb: %d", state.source, state.level, state.usb_present);

    lv_obj_t *arc            = battery_objects[state.source].arc;
    lv_obj_t *label          = battery_objects[state.source].label;
    lv_obj_t *charging_label = battery_objects[state.source].charging_label;

    /* Choose colour based on battery level:
     *  disconnected / 0%  : red
     *  1–20%              : red
     *  21–40%             : orange
     *  41–60%             : yellow
     *  61–80%             : light green
     *  81–100%            : green
     */
    lv_color_t color;
    if (state.level < 1) {
        color = lv_palette_main(LV_PALETTE_RED);
    } else if (state.level <= 20) {
        color = lv_palette_main(LV_PALETTE_RED);
    } else if (state.level <= 40) {
        color = lv_palette_main(LV_PALETTE_ORANGE);
    } else if (state.level <= 60) {
        color = lv_palette_main(LV_PALETTE_YELLOW);
    } else if (state.level <= 80) {
        color = lv_palette_lighten(LV_PALETTE_GREEN, 2);
    } else {
        color = lv_palette_main(LV_PALETTE_GREEN);
    }

    /* Update arc indicator colour and value */
    lv_obj_set_style_arc_color(arc, color, LV_PART_INDICATOR);
    lv_arc_set_value(arc, (state.level < 1) ? 0 : (int32_t)state.level);

    /* Update percentage label and re-centre (LVGL does not auto-realign on text change) */
    if (state.usb_present) {
        /* Charging: show lightning bolt in the centre, hide percentage text */
        lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_text_color(charging_label, color, 0);
        lv_obj_clear_flag(charging_label, LV_OBJ_FLAG_HIDDEN);
    } else {
        /* Not charging: show percentage text, hide lightning bolt */
        lv_obj_add_flag(charging_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_text_color(label, color, 0);
        if (state.level < 1) {
            lv_label_set_text(label, "X");
        } else {
            lv_label_set_text_fmt(label, "%u%%", state.level);
        }
        lv_obj_center(label);
        lv_obj_clear_flag(label, LV_OBJ_FLAG_HIDDEN);
    }

    lv_obj_clear_flag(arc, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(arc);
}

void battery_status_update_cb(struct battery_state state) {
    struct zmk_widget_dongle_battery_status *widget;

    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) { set_battery_symbol(widget->obj, state); }
}

static struct battery_state peripheral_battery_status_get_state(const zmk_event_t *eh) {
    const struct zmk_peripheral_battery_state_changed *ev = as_zmk_peripheral_battery_state_changed(eh);
    return (struct battery_state){
        .source = ev->source + SOURCE_OFFSET,
        .level = ev->state_of_charge,
        /* usb_present intentionally left false: always show battery percentage */
    };
}

static struct battery_state central_battery_status_get_state(const zmk_event_t *eh) {
    const struct zmk_battery_state_changed *ev = as_zmk_battery_state_changed(eh);
    return (struct battery_state) {
        .source = 0,
        .level = (ev != NULL) ? ev->state_of_charge : zmk_battery_state_of_charge(),
    };
}

static struct battery_state battery_status_get_state(const zmk_event_t *eh) {
    if (as_zmk_peripheral_battery_state_changed(eh) != NULL) {
        return peripheral_battery_status_get_state(eh);
    }
    return central_battery_status_get_state(eh);
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_dongle_battery_status, struct battery_state,
                            battery_status_update_cb, battery_status_get_state)

ZMK_SUBSCRIPTION(widget_dongle_battery_status, zmk_peripheral_battery_state_changed);

#if IS_ENABLED(CONFIG_ZMK_DONGLE_DISPLAY_DONGLE_BATTERY)
#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)

ZMK_SUBSCRIPTION(widget_dongle_battery_status, zmk_battery_state_changed);

#endif /* !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) */
#endif /* IS_ENABLED(CONFIG_ZMK_DONGLE_DISPLAY_DONGLE_BATTERY) */

int zmk_widget_dongle_battery_status_init(struct zmk_widget_dongle_battery_status *widget, lv_obj_t *parent) {
    widget->obj = lv_obj_create(parent);

    lv_obj_set_size(widget->obj, 240, BATTERY_WIDGET_H);
    lv_obj_set_style_bg_opa(widget->obj, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(widget->obj, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(widget->obj, 0, LV_PART_MAIN);
    lv_obj_clear_flag(widget->obj, LV_OBJ_FLAG_SCROLLABLE);

    int count = ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT + SOURCE_OFFSET;

    for (int i = 0; i < count; i++) {
        /* ── Arc gauge ─────────────────────────────────────────────────── */
        lv_obj_t *arc = lv_arc_create(widget->obj);
        lv_obj_set_size(arc, ARC_SIZE, ARC_SIZE);

        /* 270° sweep: gap at the bottom (7:30 → clockwise → 4:30) */
        lv_arc_set_bg_angles(arc, ARC_BG_START, ARC_BG_END);
        lv_arc_set_range(arc, 0, 100);
        lv_arc_set_value(arc, 0);
        lv_arc_set_mode(arc, LV_ARC_MODE_NORMAL);

        /* Arc stroke widths */
        lv_obj_set_style_arc_width(arc, ARC_THICKNESS, LV_PART_MAIN);
        lv_obj_set_style_arc_width(arc, ARC_THICKNESS, LV_PART_INDICATOR);

        /* Colours: dark-grey background, white indicator (overridden per level) */
        lv_obj_set_style_arc_color(arc, lv_color_hex(ARC_COLOR_BG), LV_PART_MAIN);
        lv_obj_set_style_arc_color(arc, lv_color_white(), LV_PART_INDICATOR);

        /* Hide the knob (display only – no interaction) */
        lv_obj_set_style_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
        lv_obj_set_style_pad_all(arc, 0, LV_PART_KNOB);

        /* Transparent container background */
        lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_border_width(arc, 0, LV_PART_MAIN);

        /* No click / scroll interaction */
        lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(arc, LV_OBJ_FLAG_SCROLLABLE);

        /* Horizontal placement: two arcs split the 240-px width evenly.
         * Offset from TOP_MID: i=0 → -60, i=1 → +60, i=2 → +180 … */
        lv_obj_align(arc, LV_ALIGN_TOP_MID,
                     -60 + (i * 120),
                     (BATTERY_WIDGET_H - ARC_SIZE) / 2);

        /* ── Percentage label centred inside the arc ──────────────────── */
        lv_obj_t *label = lv_label_create(arc);
        lv_obj_set_style_text_color(label, lv_color_white(), 0);
        lv_obj_set_style_text_font(label, &lv_font_unscii_8, 0);
        lv_obj_center(label);
        lv_label_set_text(label, "--");

        /* ── Charging indicator (lightning bolt) centred inside the arc ── */
        lv_obj_t *charging_label = lv_label_create(arc);
        lv_obj_set_style_text_color(charging_label, lv_palette_main(LV_PALETTE_YELLOW), 0);
        lv_obj_set_style_text_font(charging_label, &NerdFonts_Regular_20, 0);
        lv_obj_center(charging_label);
        lv_label_set_text(charging_label, "󰳲");
        lv_obj_add_flag(charging_label, LV_OBJ_FLAG_HIDDEN);

        lv_obj_add_flag(arc, LV_OBJ_FLAG_HIDDEN);

        battery_objects[i] = (struct battery_object){
            .arc            = arc,
            .label          = label,
            .charging_label = charging_label,
        };
    }

    sys_slist_append(&widgets, &widget->node);

    /* Initialize peripheral reconnection tracking */
    init_peripheral_tracking();

    widget_dongle_battery_status_init();

    return 0;
}

lv_obj_t *zmk_widget_dongle_battery_status_obj(struct zmk_widget_dongle_battery_status *widget) {
    return widget->obj;
}
