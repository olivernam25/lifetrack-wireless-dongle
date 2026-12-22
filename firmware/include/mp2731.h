#ifndef MP2731_H
#define MP2731_H

#include <zephyr/kernel.h>

/* I2C 7-bit Slave Address */
#define MP2731_I2C_ADDR             0x4B

/* MP2731 Complete Register Map */
#define MP2731_REG_IN_CURR_LIMIT    0x00
#define MP2731_REG_IN_VOLT_LIMIT    0x01
#define MP2731_REG_NTC_THERM_CFG    0x02
#define MP2731_REG_ADC_OTG_CFG      0x03
#define MP2731_REG_CHG_SYS_CFG      0x04
#define MP2731_REG_FAST_CHG_CURR    0x05
#define MP2731_REG_PRE_TERM_CURR    0x06
#define MP2731_REG_CHG_VOLT_LIMIT   0x07
#define MP2731_REG_TIMER_CFG        0x08
#define MP2731_REG_BANDGAP          0x09
#define MP2731_REG_BATFET_CFG       0x0A
#define MP2731_REG_INT_USB_DET      0x0B
#define MP2731_REG_STATUS           0x0C
#define MP2731_REG_FAULT            0x0D
#define MP2731_REG_ADC_VBATT        0x0E
#define MP2731_REG_ADC_VSYS         0x0F
#define MP2731_REG_ADC_VNTC         0x10
#define MP2731_REG_ADC_VIN          0x11
#define MP2731_REG_ADC_ICHG         0x12
#define MP2731_REG_ADC_IIN          0x13
#define MP2731_REG_PWR_MGMT_STAT    0x14
#define MP2731_REG_JEITA_CFG        0x16

typedef enum {
    MP2731_CHG_STAT_NOT_CHARGING = 0x00,
    MP2731_CHG_STAT_TRICKLE_CHARGE = 0x01,
    MP2731_CHG_STAT_CC_CHARGE = 0x02,
    MP2731_CHG_STAT_CHARGE_DONE = 0x03
} mp2731_chg_stat_t;

/**
 * @brief Check if MP2731 PMIC is attached and ready on I2C bus.
 * @return true if ready, false otherwise.
 */
bool mp2731_is_ready(void);

/**
 * @brief Initialize MP2731 PMIC driver, disable I2C Watchdog, and enable continuous ADC.
 * @return 0 on success, negative error code on failure.
 */
int mp2731_init(void);

/**
 * @brief Read a single byte from an MP2731 register.
 */
int mp2731_read_reg(uint8_t reg_addr, uint8_t *val);

/**
 * @brief Write a single byte to an MP2731 register.
 */
int mp2731_write_reg(uint8_t reg_addr, uint8_t val);

/**
 * @brief Feed / Reset the MP2731 I2C Watchdog timer.
 */
int mp2731_kick_watchdog(void);

/**
 * @brief Get charging status and active fault flags.
 */
int mp2731_get_status(mp2731_chg_stat_t *chg_stat, uint8_t *fault_reg);

/**
 * @brief Read battery voltage in millivolts (mV) from integrated ADC.
 */
int mp2731_get_vbatt_mv(uint16_t *vbatt_mv);

/**
 * @brief Read input voltage in millivolts (mV) from integrated ADC.
 */
int mp2731_get_vin_mv(uint16_t *vin_mv);

/**
 * @brief Read charge current in milliamperes (mA) from integrated ADC.
 */
int mp2731_get_ichg_ma(uint16_t *ichg_ma);

#endif