/*
 * Copyright (c) 2006-2026, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * ADS1263 32-bit ADC driver based on RT-Thread SPI framework
 *
 * Per ADS126x datasheet SBAS661C (May 2021):
 *   - ADC1: 32-bit delta-sigma, up to 38400 SPS, PGA gain 1-32
 *   - ADC2: 24-bit auxiliary delta-sigma, up to 800 SPS, PGA gain 1-128
 *   - SPI mode 1 (CPOL=0, CPHA=1), MSB first
 *   - Internal 2.5V reference, sensor excitation current sources
 */

#include "ads1263.h"
#include <rtdevice.h>
#include <stdlib.h>

#define DBG_TAG    "ads1263"
#define DBG_LVL    DBG_LOG
#include <rtdbg.h>

/*===========================================================================
 * Low-level SPI helpers
 *===========================================================================*/

static rt_err_t ads1263_write_command(ads1263_dev_t dev, rt_uint8_t cmd)
{
    struct rt_spi_message msg;

    msg.send_buf   = &cmd;
    msg.recv_buf   = RT_NULL;
    msg.length     = 1;
    msg.cs_take    = 1;
    msg.cs_release = 1;
    msg.next       = RT_NULL;

    return rt_spi_transfer_message(dev->spi_dev, &msg) == RT_NULL ? RT_EOK : -RT_ERROR;
}

static rt_err_t ads1263_write_register(ads1263_dev_t dev, rt_uint8_t addr, rt_uint8_t data)
{
    __attribute__((aligned(4))) rt_uint8_t buf[4];
    buf[0] = ADS1263_CMD_WREG(addr);
    buf[1] = 0x00;
    buf[2] = data;

    struct rt_spi_message msg;

    msg.send_buf   = buf;
    msg.recv_buf   = RT_NULL;
    msg.length     = 3;
    msg.cs_take    = 1;
    msg.cs_release = 1;
    msg.next       = RT_NULL;

    return rt_spi_transfer_message(dev->spi_dev, &msg) == RT_NULL ? RT_EOK : -RT_ERROR;
}

static rt_err_t ads1263_read_data(ads1263_dev_t dev, rt_uint8_t *data, rt_uint8_t len)
{
    struct rt_spi_message msg;

    msg.send_buf   = RT_NULL;
    msg.recv_buf   = data;
    msg.length     = len;
    msg.cs_take    = 0;
    msg.cs_release = 0;
    msg.next       = RT_NULL;

    return rt_spi_transfer_message(dev->spi_dev, &msg) == RT_NULL ? RT_EOK : -RT_ERROR;
}

static rt_err_t ads1263_send_then_recv(ads1263_dev_t dev, rt_uint8_t cmd, rt_uint8_t *data, rt_uint8_t len)
{
    struct rt_spi_message msg1, msg2;

    msg1.send_buf   = &cmd;
    msg1.recv_buf   = RT_NULL;
    msg1.length     = 1;
    msg1.cs_take    = 1;
    msg1.cs_release = 0;
    msg1.next       = &msg2;

    msg2.send_buf   = RT_NULL;
    msg2.recv_buf   = data;
    msg2.length     = len;
    msg2.cs_take    = 0;
    msg2.cs_release = 1;
    msg2.next       = RT_NULL;

    return rt_spi_transfer_message(dev->spi_dev, &msg1) == RT_NULL ? RT_EOK : -RT_ERROR;
}

/*===========================================================================
 * DRDY interrupt handler
 *===========================================================================*/

static void ads1263_drdy_isr(void *args)
{
    ads1263_dev_t dev = (ads1263_dev_t)args;
    rt_sem_release(dev->drdy_sem);
}

/*===========================================================================
 * Device creation / destruction
 *===========================================================================*/

/**
 * @brief Create and initialize ADS1263 device.
 *
 * CS pin is managed by the RT-Thread SPI framework (rt_hw_spi_device_attach).
 *
 * @param spi_dev_name  SPI device name registered via rt_hw_spi_device_attach
 * @param reset_pin     RESET/PWDN pin number, -1 if not used
 * @param start_pin     START pin number, -1 if not used (then SPI commands used)
 * @param drdy_pin      DRDY pin number, -1 if not used (then SPI polling used)
 * @return device handle, or RT_NULL on failure
 */
ads1263_dev_t ads1263_create(const char *spi_dev_name,
                              rt_base_t reset_pin,
                              rt_base_t start_pin,
                              rt_base_t drdy_pin)
{
    ads1263_dev_t dev;
    struct rt_spi_device *spi_dev;

    RT_ASSERT(spi_dev_name != RT_NULL);

    spi_dev = (struct rt_spi_device *)rt_device_find(spi_dev_name);
    if (spi_dev == RT_NULL)
    {
        LOG_E("SPI device %s not found", spi_dev_name);
        return RT_NULL;
    }

    /* Configure SPI: mode 1 (CPOL=0, CPHA=1), MSB first, 1 MHz */
    struct rt_spi_configuration cfg;
    cfg.data_width = 8;
    cfg.mode       = RT_SPI_MODE_1 | RT_SPI_MSB;
    cfg.max_hz     = 1 * 1000 * 1000;

    rt_err_t cfg_ret = rt_spi_configure(spi_dev, &cfg);
    if (cfg_ret != RT_EOK && cfg_ret != -RT_EBUSY)
    {
        LOG_E("SPI configure failed (err=%d)", cfg_ret);
        return RT_NULL;
    }

    dev = (struct ads1263_device *)rt_malloc(sizeof(struct ads1263_device));
    if (dev == RT_NULL)
    {
        LOG_E("malloc failed");
        return RT_NULL;
    }

    rt_memset(dev, 0, sizeof(struct ads1263_device));

    dev->spi_dev   = spi_dev;
    dev->reset_pin = reset_pin;
    dev->start_pin = start_pin;
    dev->drdy_pin  = drdy_pin;

    /* Configure START pin as output, default low (conversions stopped) */
    if (start_pin >= 0)
    {
        rt_pin_mode(start_pin, PIN_MODE_OUTPUT);
        rt_pin_write(start_pin, PIN_LOW);
    }

    /* Configure DRDY pin with falling-edge interrupt */
    if (drdy_pin >= 0)
    {
        dev->drdy_sem = rt_sem_create("ads_drdy", 0, RT_IPC_FLAG_FIFO);
        if (dev->drdy_sem == RT_NULL)
        {
            LOG_E("create drdy sem failed");
            rt_free(dev);
            return RT_NULL;
        }
        rt_pin_mode(drdy_pin, PIN_MODE_INPUT);
        rt_pin_attach_irq(drdy_pin, PIN_IRQ_MODE_FALLING, ads1263_drdy_isr, dev);
        rt_pin_irq_enable(drdy_pin, PIN_IRQ_ENABLE);
    }

    /* Default register configurations */
    dev->interface_cfg.timeout = ADS1263_TIMEOUT_DISABLED;
    dev->interface_cfg.status  = ADS1263_STATUS_ENABLED;
    dev->interface_cfg.crc     = ADS1263_CRC_CHECKSUM;

    dev->inpmux_cfg.muxp = ADS1263_MUX_AIN0;
    dev->inpmux_cfg.muxn = ADS1263_MUX_AIN1;

    dev->refmux_cfg.refp = ADS1263_REF_POS_INTERNAL;
    dev->refmux_cfg.refn = ADS1263_REF_NEG_INTERNAL;

    dev->mode2_cfg.bypass = ADS1263_PGA_ENABLED;
    dev->mode2_cfg.gain   = ADS1263_GAIN_1;
    dev->mode2_cfg.dr     = ADS1263_DR_2P5;

    dev->mode1_cfg.filter = ADS1263_FILTER_FIR;
    dev->mode1_cfg.sbadc  = 0;
    dev->mode1_cfg.sbpol  = 0;
    dev->mode1_cfg.sbmag  = 0;

    dev->mode0_cfg.refrev  = ADS1263_REFREV_NORMAL;
    dev->mode0_cfg.runmode = ADS1263_RUNMODE_CONTINUOUS;
    dev->mode0_cfg.chop    = ADS1263_CHOP_DISABLED;
    dev->mode0_cfg.delay   = 0;

    dev->adc2cfg_cfg.dr2   = ADS1262_DR2_10;
    dev->adc2cfg_cfg.ref2  = ADS1263_REF2_INTERNAL;
    dev->adc2cfg_cfg.gain2 = ADS1263_GAIN2_1;

    dev->adc2mux_cfg.muxp = ADS1263_ADC2_MUX_AIN0;
    dev->adc2mux_cfg.muxn = ADS1263_ADC2_MUX_AIN1;

    dev->power_cfg.intref = 1;  /* internal reference on */
    dev->power_cfg.vbias  = 0;
    dev->power_cfg.reset  = 0;

    dev->vref = 2500.0f;

    /* Hardware reset */
    ads1263_hardware_reset(dev);

    /* Apply default register configuration */
    ads1263_set_power(dev, &dev->power_cfg);
    ads1263_set_interface(dev, &dev->interface_cfg);
    ads1263_set_mode0(dev, &dev->mode0_cfg);
    ads1263_set_mode1(dev, &dev->mode1_cfg);
    ads1263_set_mode2(dev, &dev->mode2_cfg);
    ads1263_set_inpmux(dev, &dev->inpmux_cfg);
    ads1263_set_refmux(dev, &dev->refmux_cfg);
    ads1263_set_adc2cfg(dev, &dev->adc2cfg_cfg);
    ads1263_set_adc2mux(dev, &dev->adc2mux_cfg);

    LOG_I("ADS1263 initialized on %s, RESET=%d, START=%d, DRDY=%d",
          spi_dev_name, reset_pin, start_pin, drdy_pin);
    return dev;
}

/**
 * @brief Destroy device and free resources.
 */
void ads1263_destroy(ads1263_dev_t dev)
{
    RT_ASSERT(dev != RT_NULL);

    if (dev->drdy_pin >= 0)
    {
        rt_pin_irq_enable(dev->drdy_pin, PIN_IRQ_DISABLE);
        rt_pin_detach_irq(dev->drdy_pin);
        rt_sem_delete(dev->drdy_sem);
    }

    if (dev->start_pin >= 0)
    {
        rt_pin_write(dev->start_pin, PIN_LOW);
    }

    rt_free(dev);
}

/*===========================================================================
 * Hardware / software reset
 *===========================================================================*/

/**
 * @brief Hardware reset via RESET pin (300ms low pulse).
 */
void ads1263_hardware_reset(ads1263_dev_t dev)
{
    RT_ASSERT(dev != RT_NULL);

    if (dev->reset_pin < 0) return;

    rt_pin_mode(dev->reset_pin, PIN_MODE_OUTPUT);
    rt_pin_write(dev->reset_pin, PIN_HIGH);
    rt_thread_mdelay(10);
    rt_pin_write(dev->reset_pin, PIN_LOW);
    rt_thread_mdelay(300);
    rt_pin_write(dev->reset_pin, PIN_HIGH);
    rt_thread_mdelay(300);

    /* Send NOP to sync SPI interface after reset */
    ads1263_write_command(dev, ADS1263_CMD_NOP);
    rt_thread_mdelay(1);
}

/**
 * @brief Send RESET command (software reset via SPI).
 */
void ads1263_reset_command(ads1263_dev_t dev)
{
    ads1263_write_command(dev, ADS1263_CMD_RESET);
    /* 8 fCLK cycles (fCLK ≈ 7.3728 MHz → ~1.1 µs) + margin */
    rt_thread_mdelay(1);
}

/**
 * @brief Send NOP command.
 */
void ads1263_nop(ads1263_dev_t dev)
{
    ads1263_write_command(dev, ADS1263_CMD_NOP);
}

/*===========================================================================
 * Register read/write
 *===========================================================================*/

/**
 * @brief Read a single register value using RREG command.
 */
rt_uint8_t ads1263_read_register(ads1263_dev_t dev, rt_uint8_t addr)
{
    __attribute__((aligned(4))) rt_uint8_t cmds[2];
    rt_uint8_t data = 0;

    cmds[0] = ADS1263_CMD_RREG(addr);
    cmds[1] = 0x00;  /* read 1 register */

    struct rt_spi_message msg1, msg2;

    msg1.send_buf   = cmds;
    msg1.recv_buf   = RT_NULL;
    msg1.length     = 2;
    msg1.cs_take    = 1;
    msg1.cs_release = 0;
    msg1.next       = &msg2;

    msg2.send_buf   = RT_NULL;
    msg2.recv_buf   = &data;
    msg2.length     = 1;
    msg2.cs_take    = 0;
    msg2.cs_release = 1;
    msg2.next       = RT_NULL;

    rt_spi_transfer_message(dev->spi_dev, &msg1);
    return data;
}

/**
 * @brief Write a single register value using WREG command.
 *
 * This is a raw version that directly takes addr + data. The internal
 * ads1263_write_register() function with the compound address + subcommand
 * encoding is used by the typed set_*() functions below.
 */
void ads1263_write_register_raw(ads1263_dev_t dev, rt_uint8_t addr, rt_uint8_t data)
{
    ads1263_write_register(dev, addr, data);
}

/**
 * @brief Read device ID register.
 */
rt_uint8_t ads1263_read_id(ads1263_dev_t dev)
{
    return ads1263_read_register(dev, ADS1263_REG_ID);
}

/*===========================================================================
 * Register configuration setters
 *===========================================================================*/

void ads1263_set_interface(ads1263_dev_t dev, ADS1263_INTERFACE_Register *cfg)
{
    rt_uint8_t data = (cfg->timeout << 3) | (cfg->status << 2) | cfg->crc;
    ads1263_write_register(dev, ADS1263_REG_INTERFACE, data);
    dev->interface_cfg = *cfg;
}

void ads1263_set_inpmux(ads1263_dev_t dev, ADS1263_INPMUX_Register *cfg)
{
    rt_uint8_t data = (cfg->muxp << 4) | cfg->muxn;
    ads1263_write_register(dev, ADS1263_REG_INPMUX, data);
    dev->inpmux_cfg = *cfg;
}

void ads1263_set_refmux(ads1263_dev_t dev, ADS1263_REFMUX_Register *cfg)
{
    rt_uint8_t data = (cfg->refp << 3) | cfg->refn;
    ads1263_write_register(dev, ADS1263_REG_REFMUX, data);
    dev->refmux_cfg = *cfg;
}

void ads1263_set_mode0(ads1263_dev_t dev, ADS1263_MODE0_Register *cfg)
{
    rt_uint8_t data = (cfg->refrev << 7) | (cfg->runmode << 6) |
                      (cfg->chop << 4) | cfg->delay;
    ads1263_write_register(dev, ADS1263_REG_MODE0, data);
    dev->mode0_cfg = *cfg;
}

void ads1263_set_mode1(ads1263_dev_t dev, ADS1263_MODE1_Register *cfg)
{
    rt_uint8_t data = (cfg->filter << 5) | (cfg->sbadc << 4) |
                      (cfg->sbpol << 3) | cfg->sbmag;
    ads1263_write_register(dev, ADS1263_REG_MODE1, data);
    dev->mode1_cfg = *cfg;
}

void ads1263_set_mode2(ads1263_dev_t dev, ADS1263_MODE2_Register *cfg)
{
    rt_uint8_t data = (cfg->bypass << 7) | (cfg->gain << 4) | cfg->dr;
    ads1263_write_register(dev, ADS1263_REG_MODE2, data);
    dev->mode2_cfg = *cfg;
}

void ads1263_set_adc2cfg(ads1263_dev_t dev, ADS1263_ADC2CFG_Register *cfg)
{
    rt_uint8_t data = (cfg->dr2 << 6) | (cfg->ref2 << 3) | cfg->gain2;
    ads1263_write_register(dev, ADS1263_REG_ADC2CFG, data);
    dev->adc2cfg_cfg = *cfg;
}

void ads1263_set_adc2mux(ads1263_dev_t dev, ADS1263_ADC2MUX_Register *cfg)
{
    rt_uint8_t data = (cfg->muxp << 4) | cfg->muxn;
    ads1263_write_register(dev, ADS1263_REG_ADC2MUX, data);
    dev->adc2mux_cfg = *cfg;
}

void ads1263_set_power(ads1263_dev_t dev, ADS1263_POWER_Register *cfg)
{
    rt_uint8_t data = (cfg->reset << 4) | (cfg->vbias << 1) | cfg->intref;
    ads1263_write_register(dev, ADS1263_REG_POWER, data);
    dev->power_cfg = *cfg;
}

/*===========================================================================
 * Conversion control
 *===========================================================================*/

/**
 * @brief Start ADC conversion via START pin (preferred) or SPI command.
 */
void ads1263_start_adc(ads1263_dev_t dev, ADS1263_ADC adc)
{
    if (dev->start_pin >= 0)
    {
        /* START pin controls both ADC1 and ADC2 simultaneously */
        rt_pin_write(dev->start_pin, PIN_HIGH);
    }
    else
    {
        rt_uint8_t cmd = (adc == ADS1263_ADC1) ? ADS1263_CMD_START1 : ADS1263_CMD_START2;
        ads1263_write_command(dev, cmd);
    }
}

/**
 * @brief Stop ADC conversion via START pin or SPI command.
 */
void ads1263_stop_adc(ads1263_dev_t dev, ADS1263_ADC adc)
{
    if (dev->start_pin >= 0)
    {
        rt_pin_write(dev->start_pin, PIN_LOW);
    }
    else
    {
        rt_uint8_t cmd = (adc == ADS1263_ADC1) ? ADS1263_CMD_STOP1 : ADS1263_CMD_STOP2;
        ads1263_write_command(dev, cmd);
    }
}

/**
 * @brief Start conversions by setting START pin high.
 */
void ads1263_start_adc_pin(ads1263_dev_t dev)
{
    if (dev->start_pin >= 0)
    {
        rt_pin_write(dev->start_pin, PIN_HIGH);
    }
}

/**
 * @brief Stop conversions by setting START pin low.
 */
void ads1263_stop_adc_pin(ads1263_dev_t dev)
{
    if (dev->start_pin >= 0)
    {
        rt_pin_write(dev->start_pin, PIN_LOW);
    }
}

/*===========================================================================
 * Data conversion read
 *===========================================================================*/

/**
 * @brief Read ADC conversion result (raw data).
 *
 * With DRDY pin: clears stale semaphore counts, waits for next DRDY interrupt
 * via semaphore, then reads data in a single SPI transaction.
 * Without DRDY pin: falls back to SPI status-byte polling.
 *
 * @param dev  Device handle
 * @param adc  ADC1 (32-bit) or ADC2 (24-bit)
 * @return raw conversion data
 */
rt_uint32_t ads1263_read_adc(ads1263_dev_t dev, ADS1263_ADC adc)
{
    __attribute__((aligned(4))) rt_uint8_t buf[8] = {0};
    rt_uint32_t result = 0;
    rt_uint8_t cmd = (adc == ADS1263_ADC1) ? ADS1263_CMD_RDATA1 : ADS1263_CMD_RDATA2;

    if (dev->drdy_pin >= 0)
    {
        /* Drain stale semaphore counts, then wait for fresh DRDY interrupt */
        rt_sem_control(dev->drdy_sem, RT_IPC_CMD_RESET, RT_NULL);
        rt_sem_take(dev->drdy_sem, RT_WAITING_FOREVER);

        ads1263_send_then_recv(dev, cmd, buf, 5);

        if (adc == ADS1263_ADC1)
        {
            result = ((rt_uint32_t)buf[1] << 24) | ((rt_uint32_t)buf[2] << 16) |
                     ((rt_uint32_t)buf[3] << 8)  | buf[4];
        }
        else
        {
            result = ((rt_uint32_t)buf[1] << 16) | ((rt_uint32_t)buf[2] << 8) | buf[3];
        }
    }
    else
    {
        /* Fallback: poll status byte via SPI */
        if (adc == ADS1263_ADC1)
        {
            do {
                ads1263_send_then_recv(dev, cmd, buf, 5);
            } while (!(buf[0] & 0x40));
            result = ((rt_uint32_t)buf[1] << 24) | ((rt_uint32_t)buf[2] << 16) |
                     ((rt_uint32_t)buf[3] << 8)  | buf[4];
        }
        else
        {
            do {
                ads1263_send_then_recv(dev, cmd, buf, 5);
            } while (!(buf[0] & 0x80));
            result = ((rt_uint32_t)buf[1] << 16) | ((rt_uint32_t)buf[2] << 8) | buf[3];
        }
    }

    return result;
}

/**
 * @brief Read ADC1 result using DRDY pin interrupt semaphore.
 *
 * Blocks until DRDY falling edge, then reads ADC1 data.
 * Returns raw signed 32-bit value.
 *
 * @param dev  Device handle
 * @return signed ADC1 reading, or 0 on timeout/error
 */
rt_int32_t ads1263_read_adc1_drdy(ads1263_dev_t dev)
{
    __attribute__((aligned(4))) rt_uint8_t buf[5] = {0};

    if (dev->drdy_pin < 0)
        return 0;

    rt_sem_control(dev->drdy_sem, RT_IPC_CMD_RESET, RT_NULL);
    if (rt_sem_take(dev->drdy_sem, RT_WAITING_FOREVER) != RT_EOK)
        return 0;

    ads1263_send_then_recv(dev, ADS1263_CMD_RDATA1, buf, 5);

    return (rt_int32_t)(((rt_uint32_t)buf[1] << 24) | ((rt_uint32_t)buf[2] << 16) |
                        ((rt_uint32_t)buf[3] << 8)  | buf[4]);
}

/**
 * @brief Read ADC2 result using DRDY pin interrupt semaphore.
 *
 * Blocks until DRDY falling edge, then reads ADC2 data.
 * Returns raw signed 24-bit value (sign-extended to int32).
 *
 * @param dev  Device handle
 * @return signed ADC2 reading, or 0 on timeout/error
 */
rt_int32_t ads1263_read_adc2_drdy(ads1263_dev_t dev)
{
    __attribute__((aligned(4))) rt_uint8_t buf[5] = {0};

    if (dev->drdy_pin < 0)
        return 0;

    rt_sem_control(dev->drdy_sem, RT_IPC_CMD_RESET, RT_NULL);
    if (rt_sem_take(dev->drdy_sem, RT_WAITING_FOREVER) != RT_EOK)
        return 0;

    ads1263_send_then_recv(dev, ADS1263_CMD_RDATA2, buf, 5);

    rt_int32_t raw = (rt_int32_t)(((rt_uint32_t)buf[1] << 16) |
                                  ((rt_uint32_t)buf[2] << 8)  | buf[3]);
    /* Sign-extend 24-bit to 32-bit */
    if (raw & 0x800000)
        raw |= 0xFF000000;

    return raw;
}

/*===========================================================================
 * Voltage conversion
 *===========================================================================*/

static const rt_uint8_t gain_table[] = {1, 2, 4, 8, 16, 32};

/**
 * @brief Convert raw ADC data to voltage (mV) using device shadow config.
 */
float ads1263_digital_to_voltage(ads1263_dev_t dev, ADS1263_ADC adc, rt_uint32_t data)
{
    rt_int32_t s;

    if (adc == ADS1263_ADC1)
    {
        s = (rt_int32_t)data;
        rt_uint8_t g = gain_table[dev->mode2_cfg.gain];
        return (float)s * dev->vref / (float)0x7FFFFFFF / g;
    }
    else
    {
        /* ADC2: 24-bit, sign-extend from bit 23 */
        s = (rt_int32_t)(data & 0xFFFFFF);
        if (s & 0x800000) s |= 0xFF000000;
        return (float)s * dev->vref / (float)0x7FFFFF;
    }
}

/**
 * @brief Convert raw ADC data to voltage (mV) with explicit gain and vref.
 *
 * @param raw    Raw ADC reading
 * @param adc    ADC1 (32-bit) or ADC2 (24-bit signed)
 * @param vref   Reference voltage in mV (e.g. 2500.0f)
 * @param gain   PGA gain code (0=1, 1=2, 2=4, ...)
 * @return voltage in mV
 */
float ads1263_raw_to_voltage(rt_uint32_t raw, ADS1263_ADC adc, float vref, rt_uint8_t gain)
{
    rt_int32_t s;

    if (adc == ADS1263_ADC1)
    {
        s = (rt_int32_t)raw;
        rt_uint8_t g = gain_table[gain];
        return (float)s * vref / (float)0x7FFFFFFF / g;
    }
    else
    {
        /* ADC2: 24-bit, sign-extend from bit 23 */
        s = (rt_int32_t)(raw & 0xFFFFFF);
        if (s & 0x800000) s |= 0xFF000000;
        return (float)s * vref / (float)0x7FFFFF;
    }
}

/*===========================================================================
 * Calibration commands
 *===========================================================================*/

void ads1263_adc1_self_offset_cal(ads1263_dev_t dev)
{
    ads1263_write_command(dev, ADS1263_CMD_SFOCAL1);
    rt_thread_mdelay(100);
}

void ads1263_adc1_sys_offset_cal(ads1263_dev_t dev)
{
    ads1263_write_command(dev, ADS1263_CMD_SYOCAL1);
    rt_thread_mdelay(100);
}

void ads1263_adc1_sys_gain_cal(ads1263_dev_t dev)
{
    ads1263_write_command(dev, ADS1263_CMD_SYGCAL1);
    rt_thread_mdelay(100);
}

void ads1263_adc2_self_offset_cal(ads1263_dev_t dev)
{
    ads1263_write_command(dev, ADS1263_CMD_SFOCAL2);
    rt_thread_mdelay(100);
}

void ads1263_adc2_sys_offset_cal(ads1263_dev_t dev)
{
    ads1263_write_command(dev, ADS1263_CMD_SYOCAL2);
    rt_thread_mdelay(100);
}

void ads1263_adc2_sys_gain_cal(ads1263_dev_t dev)
{
    ads1263_write_command(dev, ADS1263_CMD_SYGCAL2);
    rt_thread_mdelay(100);
}

/*===========================================================================
 * Register dump
 *===========================================================================*/

static const char *reg_names[] = {
    "ID",       "POWER",    "INTERFACE","MODE0",    "MODE1",
    "MODE2",    "INPMUX",   "OFCAL0",   "OFCAL1",   "OFCAL2",
    "FSCAL0",   "FSCAL1",   "FSCAL2",   "IDACMUX",  "IDACMAG",
    "REFMUX",   "TDACP",    "TDACN",    "GPIOCON",  "GPIODIR",
    "GPIODAT",  "ADC2CFG",  "ADC2MUX",  "ADC2OFC0", "ADC2OFC1",
    "ADC2FSC0", "ADC2FSC1",
};

#define ADS1263_REG_COUNT (sizeof(reg_names) / sizeof(reg_names[0]))

static const char *dr2_names[] = { "10 SPS", "100 SPS", "400 SPS", "800 SPS" };
static const char *ref2_names[] = { "Internal", "AIN0/AIN1", "AIN2/AIN3", "AIN4/AIN5", "AVDD/AVSS" };
static const char *gain2_names[] = { "1", "2", "4", "8", "16", "32", "64", "128" };
static const char *filter_names[] = { "Sinc1", "Sinc2", "Sinc3", "Sinc4", "FIR" };
static const char *dr_names[] = {
    "2.5", "5", "10", "16.6", "20", "50", "60", "100",
    "400", "1200", "2400", "4800", "7200", "14400", "19200", "38400"
};
static const char *gain_names[] = { "1", "2", "4", "8", "16", "32" };

/**
 * @brief Print all 27 ADS1263 registers with field breakdown to console.
 */
void ads1263_dump_registers(ads1263_dev_t dev)
{
    rt_uint8_t regs[27] = {0};
    rt_uint8_t id, power, iface, mode0, mode1, mode2, inpmux;
    rt_uint8_t refmux, adc2cfg, adc2mux;
    rt_uint32_t ofc, fsc, ofc2, fsc2;

    RT_ASSERT(dev != RT_NULL);

    /* Read all registers in one pass */
    for (rt_uint8_t i = 0; i < ADS1263_REG_COUNT; i++)
    {
        regs[i] = ads1263_read_register(dev, i);
    }

    /* Aliases for readability */
    id      = regs[0x00];
    power   = regs[0x01];
    iface   = regs[0x02];
    mode0   = regs[0x03];
    mode1   = regs[0x04];
    mode2   = regs[0x05];
    inpmux  = regs[0x06];
    refmux  = regs[0x0F];
    adc2cfg = regs[0x15];
    adc2mux = regs[0x16];

    ofc  = ((rt_uint32_t)regs[0x07] << 16) | ((rt_uint32_t)regs[0x08] << 8) | regs[0x09];
    fsc  = ((rt_uint32_t)regs[0x0A] << 16) | ((rt_uint32_t)regs[0x0B] << 8) | regs[0x0C];
    ofc2 = ((rt_uint32_t)regs[0x17] << 8)  | regs[0x18];
    fsc2 = ((rt_uint32_t)regs[0x19] << 8)  | regs[0x1A];

    rt_kprintf("\n");
    rt_kprintf("╔══════════════════════════════════════════════════════════╗\n");
    rt_kprintf("║          ADS1263 Register Dump (all 27 regs)            ║\n");
    rt_kprintf("╠══════════════════════════════════════════════════════════╣\n");

    /* ---- Raw hex dump ---- */
    rt_kprintf("║ ADDR  NAME       HEX    BIN                              ║\n");
    rt_kprintf("╠══════════════════════════════════════════════════════════╣\n");
    for (rt_uint8_t i = 0; i < ADS1263_REG_COUNT; i++)
    {
        rt_uint8_t v = regs[i];
        rt_kprintf("║ 0x%02X  %-8s   0x%02X   %c%c%c%c %c%c%c%c                      ║\n",
                   i, reg_names[i], v,
                   (v & 0x80) ? '1' : '0', (v & 0x40) ? '1' : '0',
                   (v & 0x20) ? '1' : '0', (v & 0x10) ? '1' : '0',
                   (v & 0x08) ? '1' : '0', (v & 0x04) ? '1' : '0',
                   (v & 0x02) ? '1' : '0', (v & 0x01) ? '1' : '0');
    }

    /* ---- Field breakdown ---- */
    rt_kprintf("╠══════════════════════════════════════════════════════════╣\n");
    rt_kprintf("║  Field Breakdown                                        ║\n");
    rt_kprintf("╠══════════════════════════════════════════════════════════╣\n");

    /* ID */
    rt_kprintf("║ [ID]        DEV_ID=0x%X  REV_ID=0x%02X                        ║\n",
               (id >> 5) & 0x07, id & 0x1F);

    /* POWER */
    rt_kprintf("║ [POWER]     RESET=%d  VBIAS=%d  INTREF=%d                         ║\n",
               (power >> 4) & 0x01, (power >> 1) & 0x01, power & 0x01);

    /* INTERFACE */
    rt_kprintf("║ [INTERFACE] TIMEOUT=%d  STATUS=%d  CRC=%d                           ║\n",
               (iface >> 3) & 0x01, (iface >> 2) & 0x01, iface & 0x03);

    /* MODE0 */
    rt_kprintf("║ [MODE0]     REFREV=%d  RUNMODE=%d  CHOP=%d  DELAY=%d                 ║\n",
               (mode0 >> 7) & 0x01, (mode0 >> 6) & 0x01,
               (mode0 >> 4) & 0x03, mode0 & 0x0F);

    /* MODE1 */
    rt_kprintf("║ [MODE1]     FILTER=%s  SBADC=%d  SBPOL=%d  SBMAG=%d                ║\n",
               filter_names[(mode1 >> 5) & 0x07],
               (mode1 >> 4) & 0x01, (mode1 >> 3) & 0x01, mode1 & 0x07);

    /* MODE2 */
    rt_kprintf("║ [MODE2]     BYPASS=%d  GAIN=%s  DR=%s SPS                     ║\n",
               (mode2 >> 7) & 0x01,
               gain_names[(mode2 >> 4) & 0x07],
               dr_names[mode2 & 0x0F]);

    /* INPMUX */
    rt_kprintf("║ [INPMUX]    MUXP=0x%X  MUXN=0x%X                                  ║\n",
               (inpmux >> 4) & 0x0F, inpmux & 0x0F);

    /* OFC */
    rt_kprintf("║ [OFCAL]     OFC=0x%06X (%d)                               ║\n", ofc, ofc);

    /* FSC */
    rt_kprintf("║ [FSCAL]     FSC=0x%06X (%d)                               ║\n", fsc, fsc);

    /* IDACMUX */
    rt_kprintf("║ [IDACMUX]   MUX2=0x%X  MUX1=0x%X                                    ║\n",
               (regs[0x0D] >> 4) & 0x0F, regs[0x0D] & 0x0F);

    /* IDACMAG */
    rt_kprintf("║ [IDACMAG]   MAG2=0x%X  MAG1=0x%X                                    ║\n",
               (regs[0x0E] >> 4) & 0x0F, regs[0x0E] & 0x0F);

    /* REFMUX */
    rt_kprintf("║ [REFMUX]    RMUXP=0x%X  RMUXN=0x%X                                     ║\n",
               (refmux >> 3) & 0x07, refmux & 0x07);

    /* TDACP/TDACN */
    rt_kprintf("║ [TDACP]     MAGP=0x%02X  OUTP=%d                                      ║\n",
               regs[0x10] & 0x1F, (regs[0x10] >> 5) & 0x01);
    rt_kprintf("║ [TDACN]     MAGN=0x%02X  OUTN=%d                                      ║\n",
               regs[0x11] & 0x1F, (regs[0x11] >> 5) & 0x01);

    /* GPIO */
    rt_kprintf("║ [GPIOCON]   CON=0x%02X                                           ║\n", regs[0x12]);
    rt_kprintf("║ [GPIODIR]   DIR=0x%02X                                           ║\n", regs[0x13]);
    rt_kprintf("║ [GPIODAT]   DAT=0x%02X                                           ║\n", regs[0x14]);

    /* ADC2CFG */
    rt_kprintf("║ [ADC2CFG]   DR2=%s  REF2=%s  GAIN2=%s                     ║\n",
               dr2_names[(adc2cfg >> 6) & 0x03],
               ref2_names[(adc2cfg >> 3) & 0x07],
               gain2_names[adc2cfg & 0x07]);

    /* ADC2MUX */
    rt_kprintf("║ [ADC2MUX]   MUXP2=0x%X  MUXN2=0x%X                                  ║\n",
               (adc2mux >> 4) & 0x0F, adc2mux & 0x0F);

    /* ADC2 OFC / FSC */
    rt_kprintf("║ [ADC2OFC]   OFC2=0x%04X (%d)                                 ║\n", ofc2, ofc2);
    rt_kprintf("║ [ADC2FSC]   FSC2=0x%04X (%d)                                 ║\n", fsc2, fsc2);

    rt_kprintf("╚══════════════════════════════════════════════════════════╝\n\n");
}
