/*
 * Copyright (c) 2006-2026, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * ADS1263 button driver using FlexibleButton
 *
 * KEY1 (PE0): ads1263_init_cmd
 * KEY2 (PE1): ads1263_regs_cmd
 * KEY3 (PE2): ads1263_scan_ain
 * KEY4 (PE3): ads1263_read_ain0
 */

#include <rtthread.h>
#include <rtdevice.h>
#include <board.h>
#include "flexible_button.h"
#include "ads1263_sample.h"

/*===========================================================================
 * Pin definitions
 *===========================================================================*/
#define KEY1_PIN  GET_PIN(E, 0)
#define KEY2_PIN  GET_PIN(E, 1)
#define KEY3_PIN  GET_PIN(E, 2)
#define KEY4_PIN  GET_PIN(E, 3)

/*===========================================================================
 * Button enumeration
 *===========================================================================*/
typedef enum {
    KEY_ID_1 = 0,
    KEY_ID_2,
    KEY_ID_3,
    KEY_ID_4,
    KEY_COUNT,
} key_id_t;

static flex_button_t g_btn[KEY_COUNT];

/*===========================================================================
 * GPIO read helpers
 *===========================================================================*/
static uint8_t key1_read(void) { return rt_pin_read(KEY1_PIN); }
static uint8_t key2_read(void) { return rt_pin_read(KEY2_PIN); }
static uint8_t key3_read(void) { return rt_pin_read(KEY3_PIN); }
static uint8_t key4_read(void) { return rt_pin_read(KEY4_PIN); }

/*===========================================================================
 * Button callbacks
 *===========================================================================*/
static void key_callback(flex_button_t *btn)
{
    if (btn->event != FLEX_BTN_PRESS_CLICK)
        return;

    switch ((key_id_t)(btn - g_btn))
    {
    case KEY_ID_1:
        rt_kprintf("[KEY1] ads1263_init\n");
        ads1263_init_cmd();
        break;
    case KEY_ID_2:
        rt_kprintf("[KEY2] ads1263_regs\n");
        ads1263_regs_cmd();
        break;
    case KEY_ID_3:
        rt_kprintf("[KEY3] ads1263_scan_ain\n");
        ads1263_scan_ain();
        break;
    case KEY_ID_4:
        rt_kprintf("[KEY4] ads1263_read_ain0\n");
        ads1263_read_ain0();
        break;
    }
}

/*===========================================================================
 * Button scan thread
 *===========================================================================*/
static void button_scan_thread(void *arg)
{
    while (1)
    {
        flex_button_scan();
        rt_thread_mdelay(10);
    }
}

/*===========================================================================
 * Button init
 *===========================================================================*/
static int button_init(void)
{
    static uint8_t (*read_fns[])(void) = {
        key1_read, key2_read, key3_read, key4_read,
    };

    rt_pin_mode(KEY1_PIN, PIN_MODE_INPUT_PULLUP);
    rt_pin_mode(KEY2_PIN, PIN_MODE_INPUT_PULLUP);
    rt_pin_mode(KEY3_PIN, PIN_MODE_INPUT_PULLUP);
    rt_pin_mode(KEY4_PIN, PIN_MODE_INPUT_PULLUP);

    for (int i = 0; i < KEY_COUNT; i++)
    {
        g_btn[i].pressed_logic_level   = 0;
        g_btn[i].debounce_tick         = 3;
        g_btn[i].click_start_tick      = 20;
        g_btn[i].short_press_start_tick = 100;
        g_btn[i].long_press_start_tick  = 200;
        g_btn[i].long_hold_start_tick   = 300;
        g_btn[i].usr_button_read        = read_fns[i];
        g_btn[i].cb                     = (flex_button_response_callback)key_callback;

        flex_button_register(&g_btn[i]);
    }

    rt_thread_t tid = rt_thread_create("btn_scan", button_scan_thread,
                                        RT_NULL, 1024, 10, 10);
    if (tid)
        rt_thread_startup(tid);

    rt_kprintf("Buttons: KEY1(PE0) KEY2(PE1) KEY3(PE2) KEY4(PE3)\n");
    return 0;
}
INIT_APP_EXPORT(button_init);
