#include "mp2731.h"
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(mp2731, LOG_LEVEL_INF);

static const struct i2c_dt_spec pmic_i2c = I2C_DT_SPEC_GET(DT_ALIAS(pmic));
static const struct gpio_dt_spec pmic_int = GPIO_DT_SPEC_GET(DT_ALIAS(pmic_int), gpios);

static struct gpio_callback pmic_int_cb_data;
static struct k_work pmic_work;

static bool pmic_ready = false;

bool mp2731_is_ready(void) {
    return pmic_ready;
}

int mp2731_read_reg(uint8_t reg_addr, uint8_t *val) {
    if (!pmic_ready) return -ENODEV;
    return i2c_reg_read_byte_dt(&pmic_i2c, reg_addr, val);
}

int mp2731_write_reg(uint8_t reg_addr, uint8_t val) {
    if (!pmic_ready) return -ENODEV;
    return i2c_reg_write_byte_dt(&pmic_i2c, reg_addr, val);
}

int mp2731_kick_watchdog(void) {
    if (!pmic_ready) return -ENODEV;
    uint8_t reg_val;
    int ret = mp2731_read_reg(MP2731_REG_TIMER_CFG, &reg_val);
    if (ret < 0) {
        return ret;
    }

    reg_val |= BIT(3);
    return mp2731_write_reg(MP2731_REG_TIMER_CFG, reg_val);
}

int mp2731_get_status(mp2731_chg_stat_t *chg_stat, uint8_t *fault_reg) {
    if (!pmic_ready) return -ENODEV;
    uint8_t status_val = 0, fault_val = 0;
    int ret;

    ret = mp2731_read_reg(MP2731_REG_STATUS, &status_val);
    if (ret < 0) return ret;

    ret = mp2731_read_reg(MP2731_REG_FAULT, &fault_val);
    if (ret < 0) return ret;

    if (chg_stat) {
        *chg_stat = (mp2731_chg_stat_t)((status_val >> 3) & 0x03);
    }

    if (fault_reg) {
        *fault_reg = fault_val;
    }

    return 0;
}

int mp2731_get_vbatt_mv(uint16_t *vbatt_mv) {
    if (!pmic_ready) return -ENODEV;
    uint8_t raw = 0;
    int ret = mp2731_read_reg(MP2731_REG_ADC_VBATT, &raw);
    if (ret < 0) return ret;

    *vbatt_mv = (uint16_t) raw * 20;
    return 0;
}

int mp2731_get_vin_mv(uint16_t *vin_mv) {
    if (!pmic_ready) return -ENODEV;
    uint8_t raw = 0;
    int ret = mp2731_read_reg(MP2731_REG_ADC_VIN, &raw);
    if (ret < 0) return ret;

    *vin_mv = (uint16_t) raw * 60;
    return 0;
}

int mp2731_get_ichg_ma(uint16_t *ichg_ma) {
    if (!pmic_ready) return -ENODEV;
    uint8_t raw = 0;
    int ret = mp2731_read_reg(MP2731_REG_ADC_ICHG, &raw);
    if (ret < 0) return ret;

    *ichg_ma = ((uint16_t)raw * 35) / 2;
    return 0;
}

static void pmic_work_handler(struct k_work *work) {
    mp2731_chg_stat_t chg_stat = MP2731_CHG_STAT_NOT_CHARGING;
    uint8_t fault_reg = 0;
    uint16_t vbatt_mv = 0, vin_mv = 0;

    int ret = mp2731_get_status(&chg_stat, &fault_reg);
    if (ret < 0) {
        LOG_ERR("Failed to retrieve PMIC status on INT assertion!");
        return;
    }

    mp2731_get_vbatt_mv(&vbatt_mv);
    mp2731_get_vin_mv(&vin_mv);

    LOG_INF("PMIC Alert -> State: %d, Fault: 0x%02X, VBAT: %u mV, VIN: %u mV", chg_stat, fault_reg, vbatt_mv, vin_mv);
} 

static void pmic_int_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    k_work_submit(&pmic_work);
}

int mp2731_init(void)
{
    int ret;
    uint8_t reg_val = 0;

    if (!i2c_is_ready_dt(&pmic_i2c)) {
        LOG_ERR("I2C bus not ready for MP2731!");
        return -ENODEV;
    }

    if (!gpio_is_ready_dt(&pmic_int)) {
        LOG_ERR("GPIO driver not ready for PMIC INT pin!");
        return -ENODEV;
    }

    k_work_init(&pmic_work, pmic_work_handler);

    /* Configure INT pin */
    ret = gpio_pin_configure_dt(&pmic_int, GPIO_INPUT);
    if (ret < 0) return ret;

    ret = gpio_pin_interrupt_configure_dt(&pmic_int, GPIO_INT_EDGE_TO_ACTIVE);
    if (ret < 0) return ret;

    gpio_init_callback(&pmic_int_cb_data, pmic_int_isr, BIT(pmic_int.pin));
    ret = gpio_add_callback(pmic_int.port, &pmic_int_cb_data);
    if (ret < 0) return ret;

    /* Ping check directly on I2C bus */
    ret = i2c_reg_read_byte_dt(&pmic_i2c, MP2731_REG_IN_CURR_LIMIT, &reg_val);
    if (ret < 0) {
        LOG_WRN("MP2731 ping failed (%d). Running in battery/PMIC unattached mode.", ret);
        pmic_ready = false;
        return ret;
    }

    pmic_ready = true;

    /* 1. Disable I2C Watchdog timer to prevent periodic resets (REG08h bits[5:4] = 00) */
    ret = mp2731_read_reg(MP2731_REG_TIMER_CFG, &reg_val);
    if (ret == 0) {
        reg_val &= ~(BIT(5) | BIT(4)); /* WATCHDOG = 00 (Disable) */
        mp2731_write_reg(MP2731_REG_TIMER_CFG, reg_val);
    }

    /* 2. Enable continuous ADC conversions (REG03h: ADC_START=1, ADC_RATE=1) */
    ret = mp2731_read_reg(MP2731_REG_ADC_OTG_CFG, &reg_val);
    if (ret == 0) {
        reg_val |= (BIT(7) | BIT(6)); /* ADC_START = 1, ADC_RATE = 1 */
        mp2731_write_reg(MP2731_REG_ADC_OTG_CFG, reg_val);
    }

    LOG_INF("MP2731 PMIC initialized successfully (I2C Watchdog disabled, ADC active).");
    return 0;
}