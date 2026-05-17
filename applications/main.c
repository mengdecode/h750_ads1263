/*
 * Copyright (c) 2006-2026, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-05-14     RT-Thread    first version
 */


#define DBG_TAG "main"
#define DBG_LVL DBG_INFO
#include <rtdbg.h>


#include <rtthread.h>
#include <rtdevice.h>
#include <board.h>

#define LED_PIN_B    GET_PIN(E,4)
#define LED_PIN_G    GET_PIN(E,5)
#define LED_PIN_R    GET_PIN(E,6)

int main(void)
{
    // 初始化三个LED引脚为输出模式
    rt_pin_mode(LED_PIN_B, PIN_MODE_OUTPUT);
    rt_pin_mode(LED_PIN_G, PIN_MODE_OUTPUT);
    rt_pin_mode(LED_PIN_R, PIN_MODE_OUTPUT);

    // 呼吸灯参数
    const int period_ms = 15;        // PWM周期(ms)，建议10~20，越小越无闪烁
    const int max_brightness = 15;   // 最大亮度对应占空比100% (点亮 period_ms)
    int brightness = 0;              // 当前点亮时间(ms)
    int fade = 1;                    // 亮度变化方向：1=变亮，-1=变暗

    while (1)
    {
        // ---- 一个PWM周期内：先点亮三色LED，持续 brightness ms ----
        rt_pin_write(LED_PIN_R, PIN_LOW);

        rt_pin_write(LED_PIN_G, PIN_LOW);

        rt_pin_write(LED_PIN_B, PIN_LOW);

        rt_thread_mdelay(brightness);

        // ---- 然后熄灭三色LED，持续 (period_ms - brightness) ms ----
        rt_pin_write(LED_PIN_R, PIN_HIGH);
        rt_pin_write(LED_PIN_G, PIN_HIGH);
        rt_pin_write(LED_PIN_B, PIN_HIGH);
        rt_thread_mdelay(period_ms - brightness);

        // ---- 调整亮度，实现呼吸渐变 ----
        brightness += fade;
        if (brightness >= max_brightness)
        {
            brightness = max_brightness;
            fade = -1;      // 达到最亮，开始变暗
        }
        else if (brightness <= 0)
        {
            brightness = 0;
            fade = 1;       // 达到最暗，开始变亮
        }
    }

    return RT_EOK;
}




