/*
 * Copyright (c) 2024 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

/**
 * @brief Wake the screen when a peripheral reconnects
 * Called by battery widget when it detects a peripheral reconnection
 */
void brightness_wake_screen_on_reconnect(void);

#if IS_ENABLED(CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT)
/**
 * @brief Get the most recently measured ambient light level in lux.
 *
 * Written by the ambient_light_thread on every successful sensor read.
 * Returns -EAGAIN if no reading has been obtained yet.
 *
 * @param lux  Output: lux value from the APDS-9930 sensor.
 * @return 0 on success, -EAGAIN if no reading available, negative errno on sensor error.
 */
int brightness_get_als_reading(int32_t *lux);
#endif
