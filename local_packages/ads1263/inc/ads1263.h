/*
 * Copyright (c) 2006-2026, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * ADS1263 32-bit ADC driver based on RT-Thread SPI framework
 *
 * Register definitions per ADS126x datasheet (SBAS661C, May 2021).
 */

#ifndef __ADS1263_H__
#define __ADS1263_H__

#include <rtthread.h>
#include <rtdevice.h>

#ifdef __cplusplus
extern "C" {
#endif

/*===========================================================================
 * Register addresses (Table 9-34)
 *===========================================================================*/
#define ADS1263_REG_ID              0x00
#define ADS1263_REG_POWER           0x01
#define ADS1263_REG_INTERFACE       0x02
#define ADS1263_REG_MODE0           0x03
#define ADS1263_REG_MODE1           0x04
#define ADS1263_REG_MODE2           0x05
#define ADS1263_REG_INPMUX          0x06
#define ADS1263_REG_OFCAL0          0x07
#define ADS1263_REG_OFCAL1          0x08
#define ADS1263_REG_OFCAL2          0x09
#define ADS1263_REG_FSCAL0          0x0A
#define ADS1263_REG_FSCAL1          0x0B
#define ADS1263_REG_FSCAL2          0x0C
#define ADS1263_REG_IDACMUX         0x0D
#define ADS1263_REG_IDACMAG         0x0E
#define ADS1263_REG_REFMUX          0x0F
#define ADS1263_REG_TDACP           0x10
#define ADS1263_REG_TDACN           0x11
#define ADS1263_REG_GPIOCON         0x12
#define ADS1263_REG_GPIODIR         0x13
#define ADS1263_REG_GPIODAT         0x14
#define ADS1263_REG_ADC2CFG         0x15
#define ADS1263_REG_ADC2MUX         0x16
#define ADS1263_REG_ADC2OFC0        0x17
#define ADS1263_REG_ADC2OFC1        0x18
#define ADS1263_REG_ADC2FSC0        0x19
#define ADS1263_REG_ADC2FSC1        0x1A

/*===========================================================================
 * SPI Commands (Table 9-33)
 *===========================================================================*/
#define ADS1263_CMD_NOP             0x00
#define ADS1263_CMD_RESET           0x06
#define ADS1263_CMD_START1          0x08
#define ADS1263_CMD_STOP1           0x0A
#define ADS1263_CMD_START2          0x0C
#define ADS1263_CMD_STOP2           0x0E
#define ADS1263_CMD_RDATA1          0x12
#define ADS1263_CMD_RDATA2          0x14
#define ADS1263_CMD_SYOCAL1         0x16
#define ADS1263_CMD_SYGCAL1         0x17
#define ADS1263_CMD_SFOCAL1         0x19
#define ADS1263_CMD_SYOCAL2         0x1B
#define ADS1263_CMD_SYGCAL2         0x1C
#define ADS1263_CMD_SFOCAL2         0x1E

/* RREG: 0010_xxxx (0x20) | addr[4:0] */
#define ADS1263_CMD_RREG(addr)      (0x20 | ((addr) & 0x1F))
/* WREG: 0100_xxxx (0x40) | addr[4:0] */
#define ADS1263_CMD_WREG(addr)      (0x40 | ((addr) & 0x1F))

/*===========================================================================
 * INTERFACE register (0x02) field values
 *===========================================================================*/
#define ADS1263_TIMEOUT_DISABLED     0
#define ADS1263_TIMEOUT_ENABLED      1

#define ADS1263_STATUS_DISABLED      0
#define ADS1263_STATUS_ENABLED       1

#define ADS1263_CRC_DISABLED         0
#define ADS1263_CRC_CHECKSUM         1
#define ADS1263_CRC_CRC              2

/*===========================================================================
 * MODE0 register (0x03) field values
 *===========================================================================*/
#define ADS1263_REFREV_NORMAL        0
#define ADS1263_REFREV_REVERSED      1

#define ADS1263_RUNMODE_CONTINUOUS   0
#define ADS1263_RUNMODE_PULSE        1

#define ADS1263_CHOP_DISABLED        0
#define ADS1263_CHOP_ENABLED         1
#define ADS1263_CHOP_IDAC_ROTATION   2
#define ADS1263_CHOP_BOTH            3

/*===========================================================================
 * MODE1 register (0x04) filter selection
 *===========================================================================*/
#define ADS1263_FILTER_SINC1         0
#define ADS1263_FILTER_SINC2         1
#define ADS1263_FILTER_SINC3         2
#define ADS1263_FILTER_SINC4         3
#define ADS1263_FILTER_FIR           4

/*===========================================================================
 * MODE2 register (0x05) field values
 *===========================================================================*/
#define ADS1263_PGA_ENABLED          0
#define ADS1263_PGA_BYPASSED         1

#define ADS1263_GAIN_1               0
#define ADS1263_GAIN_2               1
#define ADS1263_GAIN_4               2
#define ADS1263_GAIN_8               3
#define ADS1263_GAIN_16              4
#define ADS1263_GAIN_32              5

#define ADS1263_DR_2P5               0
#define ADS1263_DR_5                 1
#define ADS1263_DR_10                2
#define ADS1263_DR_16P6              3
#define ADS1263_DR_20                4
#define ADS1263_DR_50                5
#define ADS1263_DR_60                6
#define ADS1263_DR_100               7
#define ADS1263_DR_400               8
#define ADS1263_DR_1200              9
#define ADS1263_DR_2400              10
#define ADS1263_DR_4800              11
#define ADS1263_DR_7200              12
#define ADS1263_DR_14400             13
#define ADS1263_DR_19200             14
#define ADS1263_DR_38400             15

/*===========================================================================
 * INPMUX register (0x06) / ADC2MUX register (0x16) MUX selections
 *===========================================================================*/
#define ADS1263_MUX_AIN0             0x0
#define ADS1263_MUX_AIN1             0x1
#define ADS1263_MUX_AIN2             0x2
#define ADS1263_MUX_AIN3             0x3
#define ADS1263_MUX_AIN4             0x4
#define ADS1263_MUX_AIN5             0x5
#define ADS1263_MUX_AIN6             0x6
#define ADS1263_MUX_AIN7             0x7
#define ADS1263_MUX_AIN8             0x8
#define ADS1263_MUX_AIN9             0x9
#define ADS1263_MUX_AINCOM           0xA
#define ADS1263_MUX_TEMP_POS         0xB
#define ADS1263_MUX_ANALOG_SUPPLY_POS  0xC
#define ADS1263_MUX_DIGITAL_SUPPLY_POS 0xD
#define ADS1263_MUX_TDAC_POS         0xE
#define ADS1263_MUX_FLOAT            0xF

#define ADS1263_MUX_TEMP_NEG         0xB
#define ADS1263_MUX_ANALOG_SUPPLY_NEG  0xC
#define ADS1263_MUX_DIGITAL_SUPPLY_NEG 0xD
#define ADS1263_MUX_TDAC_NEG         0xE

/* ADC2 MUX aliases */
#define ADS1263_ADC2_MUX_AIN0        0x0
#define ADS1263_ADC2_MUX_AIN1        0x1
#define ADS1263_ADC2_MUX_AIN2        0x2
#define ADS1263_ADC2_MUX_AIN3        0x3
#define ADS1263_ADC2_MUX_AIN4        0x4
#define ADS1263_ADC2_MUX_AIN5        0x5
#define ADS1263_ADC2_MUX_AIN6        0x6
#define ADS1263_ADC2_MUX_AIN7        0x7
#define ADS1263_ADC2_MUX_AIN8        0x8
#define ADS1263_ADC2_MUX_AIN9        0x9
#define ADS1263_ADC2_MUX_AINCOM      0xA
#define ADS1263_ADC2_MUX_TEMP_POS    0xB
#define ADS1263_ADC2_MUX_ANALOG_SUPPLY_POS  0xC
#define ADS1263_ADC2_MUX_DIGITAL_SUPPLY_POS 0xD
#define ADS1263_ADC2_MUX_TDAC_POS    0xE
#define ADS1263_ADC2_MUX_FLOAT       0xF

/*===========================================================================
 * REFMUX register (0x0F) field values
 *===========================================================================*/
/* Positive reference mux */
#define ADS1263_REF_POS_INTERNAL     0x0
#define ADS1263_REF_POS_EXT_AIN0     0x1
#define ADS1263_REF_POS_EXT_AIN2     0x2
#define ADS1263_REF_POS_EXT_AIN4     0x3
#define ADS1263_REF_POS_AVDD         0x4

/* Negative reference mux */
#define ADS1263_REF_NEG_INTERNAL     0x0
#define ADS1263_REF_NEG_EXT_AIN1     0x1
#define ADS1263_REF_NEG_EXT_AIN3     0x2
#define ADS1263_REF_NEG_EXT_AIN5     0x3
#define ADS1263_REF_NEG_AVSS         0x4

/*===========================================================================
 * ADC2CFG register (0x15) field values
 *===========================================================================*/
#define ADS1262_DR2_10               0x0
#define ADS1262_DR2_100              0x1
#define ADS1262_DR2_400              0x2
#define ADS1262_DR2_800              0x3

#define ADS1263_REF2_INTERNAL        0x0
#define ADS1263_REF2_EXT_AIN0_AIN1   0x1
#define ADS1263_REF2_EXT_AIN2_AIN3   0x2
#define ADS1263_REF2_EXT_AIN4_AIN5   0x3
#define ADS1263_REF2_AVDD_AVSS       0x4

#define ADS1263_GAIN2_1              0x0
#define ADS1263_GAIN2_2              0x1
#define ADS1263_GAIN2_4              0x2
#define ADS1263_GAIN2_8              0x3
#define ADS1263_GAIN2_16             0x4
#define ADS1263_GAIN2_32             0x5
#define ADS1263_GAIN2_64             0x6
#define ADS1263_GAIN2_128            0x7

/*===========================================================================
 * Enum: ADC selection
 *===========================================================================*/
typedef enum {
    ADS1263_ADC1 = 0,
    ADS1263_ADC2 = 1,
} ADS1263_ADC;

/*===========================================================================
 * Register struct types (packed for register-level composition)
 *===========================================================================*/
typedef struct {
    rt_uint8_t reserved : 4;
    rt_uint8_t timeout  : 1;
    rt_uint8_t status   : 1;
    rt_uint8_t crc      : 2;
} ADS1263_INTERFACE_Register;

typedef struct {
    rt_uint8_t muxn : 4;
    rt_uint8_t muxp : 4;
} ADS1263_INPMUX_Register;

typedef struct {
    rt_uint8_t refn : 3;
    rt_uint8_t refp : 3;
    rt_uint8_t reserved : 2;
} ADS1263_REFMUX_Register;

typedef struct {
    rt_uint8_t dr     : 4;
    rt_uint8_t gain   : 3;
    rt_uint8_t bypass : 1;
} ADS1263_MODE2_Register;

typedef struct {
    rt_uint8_t refrev  : 1;
    rt_uint8_t runmode : 1;
    rt_uint8_t chop    : 2;
    rt_uint8_t delay   : 4;
} ADS1263_MODE0_Register;

typedef struct {
    rt_uint8_t sbmag  : 3;
    rt_uint8_t sbpol  : 1;
    rt_uint8_t sbadc  : 1;
    rt_uint8_t filter : 3;
} ADS1263_MODE1_Register;

typedef struct {
    rt_uint8_t intref : 1;
    rt_uint8_t vbias  : 1;
    rt_uint8_t reserved1 : 2;
    rt_uint8_t reset  : 1;
    rt_uint8_t reserved2 : 3;
} ADS1263_POWER_Register;

typedef struct {
    rt_uint8_t gain2 : 3;
    rt_uint8_t ref2  : 3;
    rt_uint8_t dr2   : 2;
} ADS1263_ADC2CFG_Register;

typedef struct {
    rt_uint8_t muxn : 4;
    rt_uint8_t muxp : 4;
} ADS1263_ADC2MUX_Register;

/*===========================================================================
 * Device structure
 *===========================================================================*/
struct ads1263_device {
    struct rt_spi_device  *spi_dev;
    rt_base_t              reset_pin;
    rt_base_t              start_pin;
    rt_base_t              drdy_pin;
    rt_sem_t               drdy_sem;
    float                  vref;

    /* Shadow register configurations */
    ADS1263_INTERFACE_Register  interface_cfg;
    ADS1263_INPMUX_Register     inpmux_cfg;
    ADS1263_REFMUX_Register     refmux_cfg;
    ADS1263_MODE2_Register      mode2_cfg;
    ADS1263_ADC2CFG_Register    adc2cfg_cfg;
    ADS1263_ADC2MUX_Register    adc2mux_cfg;
    ADS1263_MODE0_Register      mode0_cfg;
    ADS1263_MODE1_Register      mode1_cfg;
    ADS1263_POWER_Register      power_cfg;
};

typedef struct ads1263_device *ads1263_dev_t;

/*===========================================================================
 * API function declarations
 *===========================================================================*/

/** Create and initialize ADS1263 device.
 *
 * @param spi_dev_name  RT-Thread SPI device name (e.g. "ads1263")
 * @param reset_pin     RESET pin number, -1 if not used
 * @param start_pin     START pin number, -1 if not used (falls back to SPI cmds)
 * @param drdy_pin      DRDY pin number, -1 if not used (falls back to SPI polling)
 * @return device handle, or RT_NULL on failure
 */
ads1263_dev_t ads1263_create(const char *spi_dev_name,
                              rt_base_t reset_pin,
                              rt_base_t start_pin,
                              rt_base_t drdy_pin);

/** Destroy device and free resources. */
void ads1263_destroy(ads1263_dev_t dev);

/** Hardware reset via RESET pin (300ms low, 300ms high). */
void ads1263_hardware_reset(ads1263_dev_t dev);

/* ---- Register-level configuration ---- */
void ads1263_set_interface(ads1263_dev_t dev, ADS1263_INTERFACE_Register *cfg);
void ads1263_set_inpmux(ads1263_dev_t dev, ADS1263_INPMUX_Register *cfg);
void ads1263_set_refmux(ads1263_dev_t dev, ADS1263_REFMUX_Register *cfg);
void ads1263_set_mode0(ads1263_dev_t dev, ADS1263_MODE0_Register *cfg);
void ads1263_set_mode1(ads1263_dev_t dev, ADS1263_MODE1_Register *cfg);
void ads1263_set_mode2(ads1263_dev_t dev, ADS1263_MODE2_Register *cfg);
void ads1263_set_adc2cfg(ads1263_dev_t dev, ADS1263_ADC2CFG_Register *cfg);
void ads1263_set_adc2mux(ads1263_dev_t dev, ADS1263_ADC2MUX_Register *cfg);
void ads1263_set_power(ads1263_dev_t dev, ADS1263_POWER_Register *cfg);

/** Read a single register value. */
rt_uint8_t ads1263_read_register(ads1263_dev_t dev, rt_uint8_t addr);

/** Write a single register value with the WREG command. */
void ads1263_write_register_raw(ads1263_dev_t dev, rt_uint8_t addr, rt_uint8_t data);

/** Send NOP command. */
void ads1263_nop(ads1263_dev_t dev);

/** Send RESET command (software reset). */
void ads1263_reset_command(ads1263_dev_t dev);

/* ---- Conversion control ---- */

/** Start ADC conversion via START pin or SPI command. */
void ads1263_start_adc(ads1263_dev_t dev, ADS1263_ADC adc);

/** Stop ADC conversion via START pin or SPI command. */
void ads1263_stop_adc(ads1263_dev_t dev, ADS1263_ADC adc);

/** Start conversions by setting START pin high. */
void ads1263_start_adc_pin(ads1263_dev_t dev);

/** Stop conversions by setting START pin low. */
void ads1263_stop_adc_pin(ads1263_dev_t dev);

/* ---- Data read ---- */

/** Read ADC conversion result (raw data). */
rt_uint32_t ads1263_read_adc(ads1263_dev_t dev, ADS1263_ADC adc);

/** Read ADC1 result using DRDY pin only (blocks on interrupt semaphore). */
rt_int32_t ads1263_read_adc1_drdy(ads1263_dev_t dev);

/** Read ADC2 result using DRDY pin only (blocks on interrupt semaphore). */
rt_int32_t ads1263_read_adc2_drdy(ads1263_dev_t dev);

/** Convert raw ADC data to voltage (mV). */
float ads1263_digital_to_voltage(ads1263_dev_t dev, ADS1263_ADC adc, rt_uint32_t data);

/** Convert raw ADC data to voltage (mV) with explicit gain and vref. */
float ads1263_raw_to_voltage(rt_uint32_t raw, ADS1263_ADC adc, float vref, rt_uint8_t gain);

/* ---- Calibration commands ---- */

/** ADC1 self offset calibration (SFOCAL1). */
void ads1263_adc1_self_offset_cal(ads1263_dev_t dev);

/** ADC1 system offset calibration (SYOCAL1). */
void ads1263_adc1_sys_offset_cal(ads1263_dev_t dev);

/** ADC1 system gain calibration (SYGCAL1). */
void ads1263_adc1_sys_gain_cal(ads1263_dev_t dev);

/** ADC2 self offset calibration (SFOCAL2). */
void ads1263_adc2_self_offset_cal(ads1263_dev_t dev);

/** ADC2 system offset calibration (SYOCAL2). */
void ads1263_adc2_sys_offset_cal(ads1263_dev_t dev);

/** ADC2 system gain calibration (SYGCAL2). */
void ads1263_adc2_sys_gain_cal(ads1263_dev_t dev);

/** Read device ID register. */
rt_uint8_t ads1263_read_id(ads1263_dev_t dev);

/** Print all 27 registers with field breakdown to console. */
void ads1263_dump_registers(ads1263_dev_t dev);

#ifdef __cplusplus
}
#endif

#endif /* __ADS1263_H__ */
