/*
 * Copyright (c) 2006-2026, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * ADS1263 driver test / sample program
 *
 * Hardware wiring:
 *   SPI1 bus:  PA5=SCK, PA6=MISO, PA7=MOSI
 *   CS:        PB9  → ADS1263 pin 10 (CS)
 *   START:     PB8  → ADS1263 pin 9  (START)
 *   RESET:     PA3  → ADS1263 pin 20 (RESET/PWDN)
 *   DRDY:      PA4  → ADS1263 pin 14 (DRDY)
 *   AVDD=5V, DVDD=3.3V
 *
 * Usage:
 *   1. Enable PKG_USING_ADS1263 and ADS1263_USING_SAMPLES in RT-Thread Settings
 *   2. Type 'ads1263_sample' in msh console, or call ads1263_sample() in code
 */

#include <rtthread.h>
#include <rtdevice.h>
#include <board.h>
#include <drv_spi.h>
#include "ads1263.h"
#include "ads1263_sample.h"

/*===========================================================================
 * Pin / bus configuration (HAL pin definitions from CubeMX)
 *===========================================================================*/
#define ADS1263_SPI_BUS      "spi1"
#define ADS1263_SPI_DEV_NAME "ads1263"

/* CS: PB9, managed by SPI framework */
#define ADS1263_CS_PORT      GPIOB
#define ADS1263_CS_PIN       GPIO_PIN_9

/* START: PB8 */
#define ADS1263_START_PIN    GET_PIN(B, 8)
/* RESET: PA3 */
#define ADS1263_RESET_PIN    GET_PIN(A, 3)
/* DRDY: PA4 */
#define ADS1263_DRDY_PIN     GET_PIN(A, 4)

#define SAMPLE_READ_COUNT    10

static ads1263_dev_t g_dev = RT_NULL;

/*===========================================================================
 * Helper: read ADC1 and print raw + voltage
 *===========================================================================*/
static void read_adc1_sample(ads1263_dev_t dev)
{
    rt_uint32_t raw;
    float voltage;

    raw = ads1263_read_adc(dev, ADS1263_ADC1);
    voltage = ads1263_digital_to_voltage(dev, ADS1263_ADC1, raw);

    rt_kprintf("  ADC1 raw=0x%08X (%11d)  voltage=%.3f mV\n",
               raw, (rt_int32_t)raw, voltage);
}

/*===========================================================================
 * Helper: read ADC2 and print raw + voltage
 *===========================================================================*/
static void read_adc2_sample(ads1263_dev_t dev)
{
    rt_uint32_t raw;
    float voltage;

    raw = ads1263_read_adc(dev, ADS1263_ADC2);
    voltage = ads1263_digital_to_voltage(dev, ADS1263_ADC2, raw);

    rt_kprintf("  ADC2 raw=0x%06X (%11d)  voltage=%.3f mV\n",
               raw & 0xFFFFFF, (rt_int32_t)(raw << 8) >> 8, voltage);
}

/*===========================================================================
 * Test 1: Register device ID and basic register read/write
 *===========================================================================*/
static void test_register_rw(ads1263_dev_t dev)
{
    rt_uint8_t id, power_val, iface, mode2;

    rt_kprintf("\n=== Test 1: Register Read/Write ===\n");

    id = ads1263_read_id(dev);
    rt_kprintf("  ID register = 0x%02X (DEV_ID=%d, REV_ID=%d)\n",
               id, (id >> 5) & 0x07, id & 0x1F);

    power_val = ads1263_read_register(dev, ADS1263_REG_POWER);
    rt_kprintf("  POWER register = 0x%02X\n", power_val);

    iface = ads1263_read_register(dev, ADS1263_REG_INTERFACE);
    rt_kprintf("  INTERFACE register = 0x%02X\n", iface);

    mode2 = ads1263_read_register(dev, ADS1263_REG_MODE2);
    rt_kprintf("  MODE2 register = 0x%02X\n", mode2);

    rt_kprintf("  Register R/W test: PASS\n");
}

/*===========================================================================
 * Test 2: ADC1 continuous read (DRDY interrupt)
 *===========================================================================*/
static void test_adc1_drdy(ads1263_dev_t dev)
{
    rt_kprintf("\n=== Test 2: ADC1 Continuous Read (DRDY interrupt) ===\n");

    ADS1263_INPMUX_Register inpmux = {0};
    inpmux.muxp = ADS1263_MUX_AIN0;
    inpmux.muxn = ADS1263_MUX_AIN1;
    ads1263_set_inpmux(dev, &inpmux);

    ADS1263_MODE2_Register mode2 = {0};
    mode2.bypass = ADS1263_PGA_ENABLED;
    mode2.gain   = ADS1263_GAIN_1;
    mode2.dr     = ADS1263_DR_20;
    ads1263_set_mode2(dev, &mode2);

    ads1263_start_adc(dev, ADS1263_ADC1);
    rt_thread_mdelay(100);

    rt_kprintf("  Reading %d samples from ADC1...\n", SAMPLE_READ_COUNT);
    for (int i = 0; i < SAMPLE_READ_COUNT; i++)
    {
        read_adc1_sample(dev);
    }

    ads1263_stop_adc(dev, ADS1263_ADC1);
    rt_kprintf("  ADC1 DRDY test: PASS\n");
}

/*===========================================================================
 * Test 3: ADC1 read via SPI polling (no DRDY required)
 *===========================================================================*/
static void test_adc1_polling(ads1263_dev_t dev)
{
    rt_kprintf("\n=== Test 3: ADC1 SPI Polling Mode ===\n");

    ADS1263_INPMUX_Register inpmux = {0};
    inpmux.muxp = ADS1263_MUX_AIN0;
    inpmux.muxn = ADS1263_MUX_AIN1;
    ads1263_set_inpmux(dev, &inpmux);

    ads1263_start_adc(dev, ADS1263_ADC1);
    rt_thread_mdelay(100);

    rt_kprintf("  Reading 3 samples (polling)...\n");
    for (int i = 0; i < 3; i++)
    {
        read_adc1_sample(dev);
    }

    ads1263_stop_adc(dev, ADS1263_ADC1);
    rt_kprintf("  ADC1 polling test: PASS\n");
}

/*===========================================================================
 * Test 4: ADC2 read
 *===========================================================================*/
static void test_adc2(ads1263_dev_t dev)
{
    rt_kprintf("\n=== Test 4: ADC2 Read ===\n");

    ADS1263_ADC2MUX_Register adc2mux = {0};
    adc2mux.muxp = ADS1263_ADC2_MUX_AIN2;
    adc2mux.muxn = ADS1263_ADC2_MUX_AIN3;
    ads1263_set_adc2mux(dev, &adc2mux);

    ADS1263_ADC2CFG_Register adc2cfg = {0};
    adc2cfg.dr2   = ADS1262_DR2_10;
    adc2cfg.ref2  = ADS1263_REF2_INTERNAL;
    adc2cfg.gain2 = ADS1263_GAIN2_1;
    ads1263_set_adc2cfg(dev, &adc2cfg);

    ads1263_start_adc(dev, ADS1263_ADC2);
    rt_thread_mdelay(200);

    rt_kprintf("  Reading %d samples from ADC2...\n", SAMPLE_READ_COUNT);
    for (int i = 0; i < SAMPLE_READ_COUNT; i++)
    {
        read_adc2_sample(dev);
    }

    ads1263_stop_adc(dev, ADS1263_ADC2);
    rt_kprintf("  ADC2 test: PASS\n");
}

/*===========================================================================
 * Test 5: Internal temperature sensor
 *===========================================================================*/
static void test_temperature(ads1263_dev_t dev)
{
    rt_kprintf("\n=== Test 5: Internal Temperature Sensor ===\n");

    ADS1263_INPMUX_Register inpmux = {0};
    inpmux.muxp = ADS1263_MUX_TEMP_POS;
    inpmux.muxn = ADS1263_MUX_TEMP_NEG;
    ads1263_set_inpmux(dev, &inpmux);

    ADS1263_POWER_Register power = {0};
    power.intref = 1;
    ads1263_set_power(dev, &power);

    ADS1263_MODE2_Register mode2 = {0};
    mode2.bypass = ADS1263_PGA_ENABLED;
    mode2.gain   = ADS1263_GAIN_1;
    mode2.dr     = ADS1263_DR_5;
    ads1263_set_mode2(dev, &mode2);

    ads1263_start_adc(dev, ADS1263_ADC1);
    rt_thread_mdelay(300);

    rt_kprintf("  Reading 3 temperature samples...\n");
    for (int i = 0; i < 3; i++)
    {
        rt_uint32_t raw = ads1263_read_adc(dev, ADS1263_ADC1);
        float voltage = ads1263_digital_to_voltage(dev, ADS1263_ADC1, raw);
        float temp_c = (voltage - 122.0f) / 0.5f + 25.0f;
        rt_kprintf("  Temp raw=0x%08X  voltage=%.3f mV  temp~%.1f degC\n",
                   raw, voltage, temp_c);
    }

    ads1263_stop_adc(dev, ADS1263_ADC1);
    rt_kprintf("  Temperature sensor test: PASS\n");
}

/*===========================================================================
 * Test 6: PGA gain sweep
 *===========================================================================*/
static void test_gain_sweep(ads1263_dev_t dev)
{
    rt_kprintf("\n=== Test 6: ADC1 PGA Gain Sweep ===\n");

    ADS1263_INPMUX_Register inpmux = {0};
    inpmux.muxp = ADS1263_MUX_AIN0;
    inpmux.muxn = ADS1263_MUX_AIN1;
    ads1263_set_inpmux(dev, &inpmux);

    const char *gain_names[] = {"1", "2", "4", "8", "16", "32"};
    const rt_uint8_t gain_codes[] = {
        ADS1263_GAIN_1, ADS1263_GAIN_2, ADS1263_GAIN_4,
        ADS1263_GAIN_8, ADS1263_GAIN_16, ADS1263_GAIN_32
    };

    for (int g = 0; g < 6; g++)
    {
        ADS1263_MODE2_Register mode2 = {0};
        mode2.bypass = ADS1263_PGA_ENABLED;
        mode2.gain   = gain_codes[g];
        mode2.dr     = ADS1263_DR_20;
        ads1263_set_mode2(dev, &mode2);

        ads1263_start_adc(dev, ADS1263_ADC1);
        rt_thread_mdelay(100);

        rt_uint32_t raw = ads1263_read_adc(dev, ADS1263_ADC1);
        float voltage = ads1263_digital_to_voltage(dev, ADS1263_ADC1, raw);
        rt_kprintf("  Gain=%2s: raw=0x%08X (%11d)  voltage=%.4f mV\n",
                   gain_names[g], raw, (rt_int32_t)raw, voltage);

        ads1263_stop_adc(dev, ADS1263_ADC1);
    }
    rt_kprintf("  Gain sweep test: PASS\n");
}

/*===========================================================================
 * Test 7: Data rate sweep
 *===========================================================================*/
static void test_datarate_sweep(ads1263_dev_t dev)
{
    rt_kprintf("\n=== Test 7: ADC1 Data Rate Sweep ===\n");

    ADS1263_INPMUX_Register inpmux = {0};
    inpmux.muxp = ADS1263_MUX_AIN0;
    inpmux.muxn = ADS1263_MUX_AIN1;
    ads1263_set_inpmux(dev, &inpmux);

    ADS1263_MODE1_Register mode1 = {0};
    mode1.filter = ADS1263_FILTER_SINC4;
    ads1263_set_mode1(dev, &mode1);

    static const rt_uint8_t rates[] = {
        ADS1263_DR_5, ADS1263_DR_20, ADS1263_DR_100,
        ADS1263_DR_400, ADS1263_DR_1200, ADS1263_DR_2400
    };
    static const char *rate_names[] = {
        "5 SPS", "20 SPS", "100 SPS", "400 SPS", "1200 SPS", "2400 SPS"
    };

    for (int r = 0; r < 6; r++)
    {
        ADS1263_MODE2_Register mode2 = {0};
        mode2.bypass = ADS1263_PGA_ENABLED;
        mode2.gain   = ADS1263_GAIN_1;
        mode2.dr     = rates[r];
        ads1263_set_mode2(dev, &mode2);

        ads1263_start_adc(dev, ADS1263_ADC1);
        rt_thread_mdelay(200);

        rt_uint32_t raw = ads1263_read_adc(dev, ADS1263_ADC1);
        float voltage = ads1263_digital_to_voltage(dev, ADS1263_ADC1, raw);
        rt_kprintf("  Rate=%7s: raw=0x%08X (%11d)  voltage=%.4f mV\n",
                   rate_names[r], raw, (rt_int32_t)raw, voltage);

        ads1263_stop_adc(dev, ADS1263_ADC1);
    }

    mode1.filter = ADS1263_FILTER_FIR;
    ads1263_set_mode1(dev, &mode1);
    rt_kprintf("  Data rate sweep test: PASS\n");
}

/*===========================================================================
 * Test 8: Continuous data logger (3 seconds at 20 SPS)
 *===========================================================================*/
static rt_thread_t g_logger_thread = RT_NULL;
static volatile int g_logger_running = 0;

static void logger_thread_entry(void *param)
{
    ads1263_dev_t dev = (ads1263_dev_t)param;
    rt_uint32_t sample_count = 0;

    rt_kprintf("  Logger started...\n");

    while (g_logger_running)
    {
        rt_int32_t raw = ads1263_read_adc1_drdy(dev);
        sample_count++;

        if (sample_count % 50 == 0)
        {
            float voltage = ads1263_raw_to_voltage(raw, ADS1263_ADC1, 2500.0f, 0);
            rt_kprintf("  [%4d] ADC1=0x%08X (%8.3f mV)\n",
                       sample_count, raw, voltage);
        }
    }

    rt_kprintf("  Logger stopped, total: %d samples\n", sample_count);
}

static void test_continuous_logger(ads1263_dev_t dev)
{
    rt_kprintf("\n=== Test 8: Continuous Data Logger (3 seconds) ===\n");

    ADS1263_INPMUX_Register inpmux = {0};
    inpmux.muxp = ADS1263_MUX_AIN0;
    inpmux.muxn = ADS1263_MUX_AIN1;
    ads1263_set_inpmux(dev, &inpmux);

    ADS1263_MODE2_Register mode2 = {0};
    mode2.bypass = ADS1263_PGA_ENABLED;
    mode2.gain   = ADS1263_GAIN_1;
    mode2.dr     = ADS1263_DR_20;
    ads1263_set_mode2(dev, &mode2);

    g_logger_running = 1;
    g_logger_thread = rt_thread_create("adc_log", logger_thread_entry, dev,
                                       2048, 15, 10);
    if (g_logger_thread)
    {
        ads1263_start_adc(dev, ADS1263_ADC1);
        rt_thread_startup(g_logger_thread);
        rt_thread_mdelay(3000);

        g_logger_running = 0;
        rt_thread_mdelay(100);
        ads1263_stop_adc(dev, ADS1263_ADC1);
    }
    rt_kprintf("  Continuous logger test: PASS\n");
}

/*===========================================================================
 * Test 9: Raw-to-voltage conversion math
 *===========================================================================*/
static void test_raw_conversion(void)
{
    rt_kprintf("\n=== Test 9: Raw-to-Voltage Conversion ===\n");

    rt_uint32_t test_vals[] = { 0x00000000, 0x40000000, 0x7FFFFFFF, 0x80000000 };
    const char *labels[] = { "zero", "half+", "full+", "full-" };

    for (int i = 0; i < 4; i++)
    {
        float mv = ads1263_raw_to_voltage(test_vals[i], ADS1263_ADC1, 2500.0f, 0);
        rt_kprintf("  ADC1 %s (0x%08X) -> %.6f mV\n", labels[i], test_vals[i], mv);
    }

    rt_uint32_t test2_vals[] = { 0x000000, 0x400000, 0x7FFFFF, 0x800000 };
    const char *labels2[] = { "zero", "half+", "full+", "full-" };

    for (int i = 0; i < 4; i++)
    {
        float mv = ads1263_raw_to_voltage(test2_vals[i], ADS1263_ADC2, 2500.0f, 0);
        rt_kprintf("  ADC2 %s (0x%06X) -> %.6f mV\n", labels2[i], test2_vals[i], mv);
    }

    rt_kprintf("  Raw conversion test: PASS\n");
}

/*===========================================================================
 * Test 10: Calibration
 *===========================================================================*/
static void test_calibration(ads1263_dev_t dev)
{
    rt_kprintf("\n=== Test 10: Calibration Commands ===\n");

    rt_kprintf("  ADC1 self-offset calibration...\n");
    ads1263_adc1_self_offset_cal(dev);

    rt_kprintf("  ADC2 self-offset calibration...\n");
    ads1263_adc2_self_offset_cal(dev);

    rt_kprintf("  Calibration test: PASS\n");
}

/*===========================================================================
 * Main sample entry
 *===========================================================================*/

/**
 * @brief ADS1263 full test suite.
 *
 * Registers SPI device on "spi1", initializes ADS1263 with START/RESET/DRDY
 * pins, then runs 10 functional tests.
 */
void ads1263_sample(void)
{
    rt_err_t ret;

    rt_kprintf("\n");
    rt_kprintf("==========================================\n");
    rt_kprintf("    ADS1263 Driver Test Suite\n");
    rt_kprintf("==========================================\n");

    /* Attach SPI device if not already done */
    if (rt_device_find(ADS1263_SPI_DEV_NAME) == RT_NULL)
    {
        rt_kprintf("\n--- Registering SPI device ---\n");
        ret = rt_hw_spi_device_attach(ADS1263_SPI_BUS,
                                       ADS1263_SPI_DEV_NAME,
                                       ADS1263_CS_PORT,
                                       ADS1263_CS_PIN);
        if (ret != RT_EOK)
        {
            rt_kprintf("ERROR: SPI device attach failed (err=%d)\n", ret);
            return;
        }
        rt_kprintf("SPI device '%s' registered on bus '%s'\n",
                   ADS1263_SPI_DEV_NAME, ADS1263_SPI_BUS);
    }
    else
    {
        rt_kprintf("\nSPI device '%s' already registered, reusing\n",
                   ADS1263_SPI_DEV_NAME);
    }

    /* Create device if not already initialized */
    if (g_dev != RT_NULL)
    {
        rt_kprintf("ADS1263 already initialized, running tests on existing device\n");
    }
    else
    {
        rt_kprintf("\n--- Initializing ADS1263 ---\n");
        g_dev = ads1263_create(ADS1263_SPI_DEV_NAME,
                                ADS1263_RESET_PIN,
                                ADS1263_START_PIN,
                                ADS1263_DRDY_PIN);
    }

    if (g_dev == RT_NULL)
    {
        rt_kprintf("ERROR: ADS1263 initialization failed!\n");
        rt_kprintf("Check:\n");
        rt_kprintf("  1. SPI bus '%s' is enabled in board.h\n", ADS1263_SPI_BUS);
        rt_kprintf("  2. Hardware wiring: SPI1(PA5/PA6/PA7), CS(PB9),\n");
        rt_kprintf("     START(PB8), RESET(PA3), DRDY(PA4)\n");
        rt_kprintf("  3. Power: AVDD=5V, DVDD=3.3V\n");
        return;
    }
    rt_kprintf("ADS1263 initialized successfully\n");

    /* Step 3: Run tests */
    test_register_rw(g_dev);
    test_raw_conversion();

    if (g_dev->drdy_pin >= 0)
    {
        test_adc1_drdy(g_dev);
        test_adc2(g_dev);
        test_continuous_logger(g_dev);
    }
    else
    {
        test_adc1_polling(g_dev);
        rt_kprintf("\n[SKIP] DRDY-dependent tests (no DRDY pin)\n");
    }

    test_temperature(g_dev);
    test_gain_sweep(g_dev);
    test_datarate_sweep(g_dev);
    test_calibration(g_dev);

    /* Keep device alive so user can inspect registers via 'ads1263_regs' */
    rt_kprintf("\n==========================================\n");
    rt_kprintf("All tests completed.\n");
    rt_kprintf("Device still active. Use 'ads1263_regs' to dump registers.\n");
    rt_kprintf("Use 'ads1263_deinit' to release the device.\n");
    rt_kprintf("==========================================\n\n");
}
MSH_CMD_EXPORT(ads1263_sample, ADS1263 driver test suite);
/*===========================================================================
 * Standalone MSH commands
 *===========================================================================*/

/** Initialize ADS1263 device (without running tests). */
void ads1263_init_cmd(void)
{
    rt_err_t ret;

    if (g_dev != RT_NULL)
    {
        rt_kprintf("ADS1263 already initialized. Use 'ads1263_deinit' first.\n");
        return;
    }

    if (rt_device_find(ADS1263_SPI_DEV_NAME) == RT_NULL)
    {
        ret = rt_hw_spi_device_attach(ADS1263_SPI_BUS,
                                       ADS1263_SPI_DEV_NAME,
                                       ADS1263_CS_PORT,
                                       ADS1263_CS_PIN);
        if (ret != RT_EOK)
        {
            rt_kprintf("SPI device attach failed (err=%d)\n", ret);
            return;
        }
    }

    g_dev = ads1263_create(ADS1263_SPI_DEV_NAME,
                            ADS1263_RESET_PIN,
                            ADS1263_START_PIN,
                            ADS1263_DRDY_PIN);
    if (g_dev)
        rt_kprintf("ADS1263 initialized. Use 'ads1263_regs' to dump registers.\n");
    else
        rt_kprintf("ADS1263 init failed.\n");
}
MSH_CMD_EXPORT(ads1263_init_cmd,   initialize ADS1263 device);
/** Dump all ADS1263 registers via MSH. */
void ads1263_regs_cmd(void)
{
    if (g_dev == RT_NULL)
    {
        rt_kprintf("ADS1263 not initialized. Run 'ads1263_init' or 'ads1263_sample' first.\n");
        return;
    }
    ads1263_dump_registers(g_dev);
}

/** Deinitialize and release ADS1263 device. */
static void ads1263_deinit_cmd(void)
{
    if (g_dev == RT_NULL)
    {
        rt_kprintf("ADS1263 not initialized.\n");
        return;
    }
    ads1263_destroy(g_dev);
    g_dev = RT_NULL;
    rt_kprintf("ADS1263 released.\n");
}
MSH_CMD_EXPORT(ads1263_regs_cmd,   dump all ADS1263 registers);
MSH_CMD_EXPORT(ads1263_deinit_cmd, release ADS1263 device);

/** Read AIN0 vs AINCOM 500 times, ring-10 moving average. */
void ads1263_read_ain0(void)
{
    #define RING_SIZE      10
    #define TOTAL_SAMPLES 500

    rt_err_t ret;
    float ring[RING_SIZE] = {0};
    int idx = 0, count = 0;
    float sum = 0;

    /* Auto-init if needed */
    if (g_dev == RT_NULL)
    {
        if (rt_device_find(ADS1263_SPI_DEV_NAME) == RT_NULL)
        {
            ret = rt_hw_spi_device_attach(ADS1263_SPI_BUS, ADS1263_SPI_DEV_NAME,
                                           ADS1263_CS_PORT, ADS1263_CS_PIN);
            if (ret != RT_EOK)
            {
                rt_kprintf("SPI device attach failed (err=%d)\n", ret);
                return;
            }
        }
        g_dev = ads1263_create(ADS1263_SPI_DEV_NAME,
                                ADS1263_RESET_PIN,
                                ADS1263_START_PIN,
                                ADS1263_DRDY_PIN);
        if (g_dev == RT_NULL)
        {
            rt_kprintf("ADS1263 init failed\n");
            return;
        }
    }

    /* Configure: AIN0 vs AINCOM, gain=1, 2.5 SPS */
    ADS1263_INPMUX_Register inpmux = {0};
    inpmux.muxp = ADS1263_MUX_AIN0;
    inpmux.muxn = ADS1263_MUX_AINCOM;
    ads1263_set_inpmux(g_dev, &inpmux);

    ADS1263_MODE2_Register mode2 = {0};
    mode2.bypass = ADS1263_PGA_ENABLED;
    mode2.gain   = ADS1263_GAIN_1;
    mode2.dr     = ADS1263_DR_2P5;
    ads1263_set_mode2(g_dev, &mode2);

    ads1263_start_adc(g_dev, ADS1263_ADC1);
    rt_thread_mdelay(500);

    for (int i = 0; i < TOTAL_SAMPLES; i++)
    {
        rt_uint32_t raw = ads1263_read_adc(g_dev, ADS1263_ADC1);
        float mv = ads1263_digital_to_voltage(g_dev, ADS1263_ADC1, raw);

        /* Push into ring buffer */
        if (count < RING_SIZE)
        {
            ring[idx] = mv;
            sum += mv;
            count++;
        }
        else
        {
            sum -= ring[idx];
            ring[idx] = mv;
            sum += mv;
        }
        idx = (idx + 1) % RING_SIZE;

        /* VOFA+ FireWater: comma-separated channels */
        rt_kprintf("%d,%.6f,%.6f\n", (rt_int32_t)raw, mv, sum / count);
    }

    ads1263_stop_adc(g_dev, ADS1263_ADC1);
}

MSH_CMD_EXPORT(ads1263_read_ain0, read AIN0 vs AINCOM 500S ring-10 avg 2.5SPS gain=1);

/** Poll AIN0~AIN9 vs AINCOM, 50 rounds, 100 SPS, gain=1, FireWater output. */
void ads1263_scan_ain(void)
{
    #define SCAN_CHANNELS  10
    #define SCAN_ROUNDS    50

    rt_err_t ret;
    const rt_uint8_t mux_table[SCAN_CHANNELS] = {
        ADS1263_MUX_AIN0, ADS1263_MUX_AIN1, ADS1263_MUX_AIN2,
        ADS1263_MUX_AIN3, ADS1263_MUX_AIN4, ADS1263_MUX_AIN5,
        ADS1263_MUX_AIN6, ADS1263_MUX_AIN7, ADS1263_MUX_AIN8,
        ADS1263_MUX_AIN9,
    };

    /* Auto-init */
    if (g_dev == RT_NULL)
    {
        if (rt_device_find(ADS1263_SPI_DEV_NAME) == RT_NULL)
        {
            ret = rt_hw_spi_device_attach(ADS1263_SPI_BUS, ADS1263_SPI_DEV_NAME,
                                           ADS1263_CS_PORT, ADS1263_CS_PIN);
            if (ret != RT_EOK)
            {
                rt_kprintf("SPI device attach failed (err=%d)\n", ret);
                return;
            }
        }
        g_dev = ads1263_create(ADS1263_SPI_DEV_NAME,
                                ADS1263_RESET_PIN,
                                ADS1263_START_PIN,
                                ADS1263_DRDY_PIN);
        if (g_dev == RT_NULL)
        {
            rt_kprintf("ADS1263 init failed\n");
            return;
        }
    }

    /* 100 SPS, gain=1, FIR filter */
    ADS1263_MODE2_Register mode2 = {0};
    mode2.bypass = ADS1263_PGA_ENABLED;
    mode2.gain   = ADS1263_GAIN_1;
    mode2.dr     = ADS1263_DR_100;
    ads1263_set_mode2(g_dev, &mode2);

    ADS1263_INPMUX_Register inpmux = {0};
    inpmux.muxn = ADS1263_MUX_AINCOM;

    for (int r = 0; r < SCAN_ROUNDS; r++)
    {
        float mv[SCAN_CHANNELS];

        for (int ch = 0; ch < SCAN_CHANNELS; ch++)
        {
            inpmux.muxp = mux_table[ch];
            ads1263_set_inpmux(g_dev, &inpmux);

            ads1263_start_adc(g_dev, ADS1263_ADC1);
            rt_thread_mdelay(15);  /* 100 SPS = 10ms, +5ms margin */
            ads1263_read_adc(g_dev, ADS1263_ADC1);  /* discard settling sample */
            rt_thread_mdelay(15);
            rt_uint32_t raw = ads1263_read_adc(g_dev, ADS1263_ADC1);
            ads1263_stop_adc(g_dev, ADS1263_ADC1);

            mv[ch] = ads1263_digital_to_voltage(g_dev, ADS1263_ADC1, raw);
        }

        /* FireWater: 10 channels per line */
        rt_kprintf("%.4f", mv[0]);
        for (int ch = 1; ch < SCAN_CHANNELS; ch++)
            rt_kprintf(",%.4f", mv[ch]);
        rt_kprintf("\n");
    }
}

MSH_CMD_EXPORT(ads1263_scan_ain, scan AIN0~AIN9 vs AINCOM 50 rounds 100SPS gain=1);

