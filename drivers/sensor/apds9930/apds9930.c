/*
 * Copyright (c) 2024 The ZMK Contributors
 * SPDX-License-Identifier: MIT
 *
 * Driver for the Avago APDS9930 ambient light and proximity sensor.
 * Only the ambient light sensing (ALS) channel is implemented, as
 * that is all that is required for backlight auto-brightness.
 */

#define DT_DRV_COMPAT avago_apds9930

#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>

LOG_MODULE_REGISTER(apds9930, CONFIG_SENSOR_LOG_LEVEL);

/* APDS9930 command register: CMD bit must always be set */
#define APDS9930_CMD_BIT       0x80
#define APDS9930_CMD_AUTO_INC  0x20

/* Register addresses (combined with APDS9930_CMD_BIT for access) */
#define APDS9930_REG_ENABLE    0x00
#define APDS9930_REG_ATIME     0x01
#define APDS9930_REG_CONTROL   0x0F
#define APDS9930_REG_ID        0x12
#define APDS9930_REG_STATUS    0x13
#define APDS9930_REG_CH0DATAL  0x14

/* Enable register bits */
#define APDS9930_ENABLE_PON    BIT(0) /* Power ON */
#define APDS9930_ENABLE_AEN    BIT(1) /* ALS Enable */

/* Status register bits */
#define APDS9930_STATUS_AVALID BIT(0) /* ALS data valid (integration cycle complete) */

/* Control register: ALS gain */
#define APDS9930_AGAIN_1X      0x00
#define APDS9930_AGAIN_8X      0x01
#define APDS9930_AGAIN_16X     0x02
#define APDS9930_AGAIN_120X    0x03

/*
 * ATIME = 0xDB gives 100 ms integration time (recommended for lux calc).
 * Number of integration cycles = 256 - ATIME = 37; each cycle = 2.73 ms.
 * Max ADC count at 100 ms = 37 * 1024 = 37888.
 */
#define APDS9930_ATIME_100MS   0xDB

/*
 * Lux calculation coefficients (scaled by 1000 to avoid floating point):
 *   IAC1 = CH0 - B * CH1
 *   IAC2 = C * CH0 - D * CH1
 *   IAC  = max(IAC1, IAC2, 0)
 *   LPC  = GA * DF / (ALSIT * AGAIN)
 *   Lux  = IAC * LPC
 *
 * Standard Avago coefficients for open-air (no cover glass):
 *   GA = 0.48, DF = 52, B = 1.862, C = 0.755, D = 1.330
 * With ALSIT = 100 ms and AGAIN = 1x:
 *   LPC = 0.48 * 52 / 100 = 0.2496
 */
#define APDS9930_LUX_B_SCALED    1862 /* B * 1000 */
#define APDS9930_LUX_C_SCALED     755 /* C * 1000 */
#define APDS9930_LUX_D_SCALED    1330 /* D * 1000 */
/* GA * DF * 1000 = 0.48 * 52 * 1000 = 24960 */
#define APDS9930_LUX_GADF_SCALED 24960

struct apds9930_data {
    uint16_t ch0;
    uint16_t ch1;
};

struct apds9930_config {
    struct i2c_dt_spec i2c;
};

static inline int apds9930_reg_write(const struct device *dev, uint8_t reg, uint8_t val)
{
    const struct apds9930_config *cfg = dev->config;
    uint8_t buf[2] = {APDS9930_CMD_BIT | reg, val};

    return i2c_write_dt(&cfg->i2c, buf, sizeof(buf));
}

static inline int apds9930_reg_read(const struct device *dev, uint8_t reg, uint8_t *val)
{
    const struct apds9930_config *cfg = dev->config;
    uint8_t cmd = APDS9930_CMD_BIT | reg;

    return i2c_write_read_dt(&cfg->i2c, &cmd, 1, val, 1);
}

static inline int apds9930_burst_read(const struct device *dev, uint8_t reg, uint8_t *buf,
                                       size_t len)
{
    const struct apds9930_config *cfg = dev->config;
    uint8_t cmd = APDS9930_CMD_BIT | APDS9930_CMD_AUTO_INC | reg;

    return i2c_write_read_dt(&cfg->i2c, &cmd, 1, buf, len);
}

static int apds9930_sample_fetch(const struct device *dev, enum sensor_channel chan)
{
    struct apds9930_data *data = dev->data;
    uint8_t buf[4];
    uint8_t status;
    int rc;

    if (chan != SENSOR_CHAN_ALL && chan != SENSOR_CHAN_LIGHT) {
        return -ENOTSUP;
    }

    /* Check AVALID bit: ALS integration cycle must complete before data is valid */
    rc = apds9930_reg_read(dev, APDS9930_REG_STATUS, &status);
    if (rc < 0) {
        LOG_ERR("Failed to read STATUS: %d", rc);
        return rc;
    }
    if (!(status & APDS9930_STATUS_AVALID)) {
        return -EAGAIN;
    }

    /* Read CH0 and CH1 (4 bytes, auto-increment from CH0DATAL) */
    rc = apds9930_burst_read(dev, APDS9930_REG_CH0DATAL, buf, sizeof(buf));
    if (rc < 0) {
        LOG_ERR("Failed to read ALS data: %d", rc);
        return rc;
    }

    data->ch0 = (uint16_t)buf[0] | ((uint16_t)buf[1] << 8);
    data->ch1 = (uint16_t)buf[2] | ((uint16_t)buf[3] << 8);

    LOG_DBG("CH0=%u CH1=%u", data->ch0, data->ch1);

    return 0;
}

static int apds9930_channel_get(const struct device *dev, enum sensor_channel chan,
                                 struct sensor_value *val)
{
    const struct apds9930_data *data = dev->data;

    if (chan != SENSOR_CHAN_LIGHT) {
        return -ENOTSUP;
    }

    /*
     * Compute lux using the IAC formula:
     *   IAC1 = CH0 - B * CH1          (scaled: * 1000)
     *   IAC2 = C * CH0 - D * CH1      (scaled: * 1000)
     *   IAC  = max(IAC1, IAC2, 0)
     *   Lux  = IAC * GA * DF / (ALSIT * AGAIN * 1000)
     *        = IAC * 24960 / (100 * 1 * 1000)
     *        = IAC * 24960 / 100000
     */
    int32_t iac1 = (int32_t)data->ch0 * 1000 - (int32_t)APDS9930_LUX_B_SCALED * data->ch1;
    int32_t iac2 =
        (int32_t)APDS9930_LUX_C_SCALED * data->ch0 - (int32_t)APDS9930_LUX_D_SCALED * data->ch1;
    int32_t iac = MAX(MAX(iac1, iac2), 0);

    int32_t lux = (int32_t)((int64_t)iac * APDS9930_LUX_GADF_SCALED / (100LL * 1000LL * 1000LL));

    val->val1 = lux;
    val->val2 = 0;

    return 0;
}

static const struct sensor_driver_api apds9930_driver_api = {
    .sample_fetch = apds9930_sample_fetch,
    .channel_get = apds9930_channel_get,
};

static int apds9930_init(const struct device *dev)
{
    const struct apds9930_config *cfg = dev->config;
    uint8_t id;
    int rc;

    if (!i2c_is_ready_dt(&cfg->i2c)) {
        LOG_ERR("I2C bus not ready");
        return -ENODEV;
    }

    /* Read device ID to verify communication */
    rc = apds9930_reg_read(dev, APDS9930_REG_ID, &id);
    if (rc < 0) {
        LOG_ERR("Failed to read device ID: %d", rc);
        return rc;
    }
    LOG_DBG("APDS9930 ID: 0x%02x", id);

    /* Power on the device */
    rc = apds9930_reg_write(dev, APDS9930_REG_ENABLE, APDS9930_ENABLE_PON);
    if (rc < 0) {
        LOG_ERR("Failed to power on: %d", rc);
        return rc;
    }

    /* Wait for oscillator warm-up (>2.4 ms per datasheet) */
    k_msleep(5);

    /* Set ALS integration time to 100 ms */
    rc = apds9930_reg_write(dev, APDS9930_REG_ATIME, APDS9930_ATIME_100MS);
    if (rc < 0) {
        LOG_ERR("Failed to set ATIME: %d", rc);
        return rc;
    }

    /* Set ALS gain to 1x */
    rc = apds9930_reg_write(dev, APDS9930_REG_CONTROL, APDS9930_AGAIN_1X);
    if (rc < 0) {
        LOG_ERR("Failed to set gain: %d", rc);
        return rc;
    }

    /* Enable power and ALS */
    rc = apds9930_reg_write(dev, APDS9930_REG_ENABLE,
                             APDS9930_ENABLE_PON | APDS9930_ENABLE_AEN);
    if (rc < 0) {
        LOG_ERR("Failed to enable ALS: %d", rc);
        return rc;
    }

    LOG_DBG("APDS9930 initialized");

    return 0;
}

#define APDS9930_DEFINE(inst)                                                                      \
    static struct apds9930_data apds9930_data_##inst;                                              \
    static const struct apds9930_config apds9930_config_##inst = {                                 \
        .i2c = I2C_DT_SPEC_INST_GET(inst),                                                        \
    };                                                                                             \
    DEVICE_DT_INST_DEFINE(inst, apds9930_init, NULL, &apds9930_data_##inst,                       \
                           &apds9930_config_##inst, POST_KERNEL, CONFIG_SENSOR_INIT_PRIORITY,     \
                           &apds9930_driver_api);

DT_INST_FOREACH_STATUS_OKAY(APDS9930_DEFINE)
