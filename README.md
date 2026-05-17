# ADS1263 32-bit ADC Driver on STM32H750

基于 RT-Thread SPI 框架的 ADS1263 高精度 32 位 ΔΣ ADC 驱动，支持 ADC1(32-bit) + ADC2(24-bit) 双通道采集，提供完整寄存器级 API、10 项自动化测试套件、VOFA+ 上位机实时波形输出。

## 目录

- [1. ADS1263 芯片简介](#1-ads1263-芯片简介)
- [2. 硬件接线](#2-硬件接线)
- [3. 工程目录结构](#3-工程目录结构)
- [4. 驱动架构设计](#4-驱动架构设计)
- [5. MSH 命令详解](#5-msh-命令详解)
- [6. API 参考](#6-api-参考)
- [7. 按键功能](#7-按键功能)
- [8. VOFA+ 上位机集成](#8-vofa-上位机集成)
- [9. 编译与运行](#9-编译与运行)
- [10. 测试套件说明](#10-测试套件说明)
- [11. 典型应用场景](#11-典型应用场景)
- [12. 常见问题排查](#12-常见问题排查)
- [13. 二次开发指南](#13-二次开发指南)

---

## 1. ADS1263 芯片简介

| H750 核心板 | ADS1263 模块 |
|:---:|:---:|
| ![H750](local_packages/ads1263/doc/H750.png) | ![ADS1263](local_packages/ads1263/doc/ADS1263.png) |


**ADS1263** 是德州仪器 (TI) 推出的高性能 32 位 ΔΣ ADC，广泛用于电子秤、应变计、热电阻 (RTD)、热电偶等高精度测量场景。

### 核心参数一览

| 参数 | ADC1 | ADC2 |
|:---|:---|:---|
| 分辨率 | **32 bit** (二进制补码) | **24 bit** (二进制补码) |
| 最高采样率 | 38,400 SPS | 800 SPS |
| PGA 增益 | 1 / 2 / 4 / 8 / 16 / 32 | 1 / 2 / 4 / 8 / 16 / 32 / 64 / 128 |
| 数字滤波器 | Sinc1~4 / FIR | Sinc1~4 / FIR |
| 斩波模式 | 支持 (含 IDAC 旋转斩波) | — |
| 模拟输入 | 11 路 (AIN0~AIN9 + AINCOM) | 复用 ADC1 输入 |
| 基准电压 | 内置 2.5V 或外部输入 | 内置 2.5V 或外部输入 |
| 内部传感器 | 温度传感器 | — |
| IDAC 激励电流 | 2 路可编程 (50~2500 μA) | — |
| SPI 模式 | Mode 1 (CPOL=0, CPHA=1) | 与 ADC1 共用总线 |
| 封装 | TQFP-28 | — |
| 噪声 (典型, Gain=1, 20 SPS) | 0.19 μVrms | — |
| 有效分辨率 (Gain=1, 20 SPS) | 23.5 bit (ENOB) | — |

### 关键特性

- **双 ADC 架构**：主 ADC (ADC1) 负责高精度测量，辅助 ADC (ADC2) 可用于参考通道或冗余测量
- **PGA 可编程增益**：ADC1 最大 32 倍，ADC2 最大 128 倍，适合微弱信号 (如传感器桥路 mV 级输出)
- **5 种数字滤波器**：Sinc1/Sinc2/Sinc3/Sinc4/FIR，可根据噪声抑制和响应速度需求灵活选择
- **系统校准**：支持自偏移校准 (SFOCAL)、系统偏移校准 (SYOCAL)、系统增益校准 (SYGCAL)
- **SPI CRC/超时/状态**：可选 SPI 数据完整性校验和通信超时保护
- **IDAC 传感器激励**：两路独立可编程电流源，可直接驱动电阻式传感器

---

## 2. 硬件接线

### 2.1 SPI + 控制信号

| STM32H750 (SPI1) | ADS1263 引脚 | 信号说明 |
|:---|:---|:---|
| PA5 (SCK) | Pin 11 (SCLK) | SPI 时钟 (最高 20 MHz) |
| PA6 (MISO) | Pin 13 (DOUT/DRDY) | SPI 主入从出 (ADC→MCU) |
| PA7 (MOSI) | Pin 12 (DIN) | SPI 主出从入 (MCU→ADC) |
| PB9 (CS) | Pin 10 (CS) | SPI 片选 (低有效) |
| PB8 (START) | Pin 9 (START) | 启动 ADC 转换 |
| PA3 (RESET) | Pin 20 (RESET/PWDN) | 硬件复位 (低有效) |
| PA4 (DRDY) | Pin 14 (DRDY) | 转换数据就绪中断 |

> **注意**：ADS1263 的 DOUT 和 DRDY 在 Pin 13 上复用——当 DRDY 拉低时表示转换完成，随后通过 SPI 读取数据时 Pin 13 切换为 DOUT 输出数据。本驱动通过独立的 GPIO 中断 (PA4 → Pin 14 独立 DRDY 引脚) 实现高效零等待数据采集。

### 2.2 电源

| 电源轨 | 引脚 | 电压范围 | 说明 |
|:---|:---|:---|:---|
| AVDD | Pin 6 | 4.75V ~ 5.25V | 模拟电源 |
| DVDD | Pin 19 | 2.7V ~ 5.25V | 数字电源 (推荐 3.3V) |
| AVSS | Pin 7 | GND | 模拟地 |
| DGND | Pin 18 | GND | 数字地 |

> **重要**：AVDD 必须稳定供电，建议在 AVDD 和 AVSS 之间并联 10 μF 钽电容 + 0.1 μF 陶瓷电容。DVDD 与 DGND 之间靠近引脚放置 0.1 μF 去耦电容。

### 2.3 按键

4 个按键作为快捷操作入口，调试和生产测试时无需串口终端：

| 按键 | H750 GPIO | 触发功能 |
|:---|:---|:---|
| KEY1 | PE0 | 初始化 ADS1263 设备 |
| KEY2 | PE1 | 打印全部 27 个寄存器 (含位域分解) |
| KEY3 | PE2 | 扫描 AIN0~AIN9 全部模拟通道 |
| KEY4 | PE3 | AIN0 单通道采集 500 次 + 10 点环形均值 |

按键接法：GPIO 配置为内部上拉输入，按键另一端接 GND，按下时读取低电平。FlexibleButton 库提供 10ms 扫描线程 + 20ms 消抖 + 短按/长按/长保持识别。

---

## 3. 工程目录结构

```
h750/
├── applications/
│   ├── main.c                   # 主程序 (RGB 呼吸灯)
│   ├── button.c                 # 4 键按键驱动 (FlexibleButton 库)
│   └── SConscript               # applications 构建脚本
├── cubemx/                      # STM32CubeMX 硬件配置代码
│   ├── Inc/                     # 头文件 (main.h / hal_conf.h / it.h)
│   ├── Src/                     # 源文件 (main.c / hal_msp.c / it.c / system.c)
│   └── cubemx.ioc               # CubeMX 工程配置 (引脚/时钟树/外设)
├── local_packages/ads1263/
│   ├── inc/
│   │   ├── ads1263.h            # 驱动头文件 (全部寄存器定义、位域结构体、API 声明)
│   │   └── ads1263_sample.h     # 公共测试函数声明 (供 button.c 跨文件调用)
│   ├── src/
│   │   └── ads1263.c            # 驱动核心实现 (~800 行: SPI 读写、校准、转换、寄存器 dump)
│   ├── samples/
│   │   └── ads1263_sample.c     # 10 项测试套件 + 6 个 MSH 命令 (含 VOFA+ 输出)
│   ├── doc/
│   │   ├── H750.png             # H750 核心板实物图
│   │   ├── ADS1263.png          # ADS1263 模块实物图
│   │   ├── H750+ADS1263.jpg     # 核心板 + 模块 连接实物图
│   │   ├── KEY1.png             # KEY1 初始化设备截图
│   │   ├── KEY2.png             # KEY2 寄存器 Dump 截图
│   │   ├── KEY3.png             # KEY3 10 通道扫描截图
│   │   ├── KEY3_1.png           # KEY3 VOFA+ 波形截图
│   │   ├── KEY4.png             # KEY4 均值采集截图
│   │   ├── KEY4_1.png           # KEY4 VOFA+ 波形截图
│   │   └── ads1263.pdf          # ADS1263 官方数据手册
│   ├── Kconfig                  # menuconfig 图形化配置
│   └── SConscript               # scons 构建脚本
├── drivers/
│   ├── board.c / board.h        # RT-Thread 板级初始化 + 硬件配置宏
│   ├── drv_spi.c                # STM32H7 SPI 总线驱动
│   ├── drv_gpio.c               # GPIO 引脚驱动
│   ├── drv_usart.c              # USART 串口驱动 (finsh 控制台)
│   ├── drv_clk.c / drv_adc.c / drv_pwm.c / drv_eth.c ...  # 其他 MCU 外设驱动 (共 16 个)
│   └── include/config/          # 外设引脚/DMA 参数配置 (spi_config.h 等 9 个)
├── libraries/
│   ├── CMSIS/                   # ARM CMSIS (启动文件 / 内核头文件 / DSP 库)
│   └── STM32H7xx_HAL_Driver/    # STM32H7 HAL 库 (Inc + Src)
├── linkscripts/
│   └── STM32H750VBTx/link.lds   # GCC 链接脚本 (Flash/RAM 分区)
├── rt-thread/                    # RT-Thread 嵌入式实时操作系统内核
│   ├── src/                     # 内核源码 (thread / ipc / timer / scheduler 等 ~20 文件)
│   ├── include/                 # 内核头文件 (rtthread.h / rtdef.h 等)
│   ├── components/              # 组件 (dfs / drivers 框架 / finsh / net / libc 等)
│   ├── libcpu/arm/cortex-m7/    # Cortex-M7 移植 (上下文切换 / 异常处理)
│   └── tools/                   # 构建辅助工具
├── packages/
│   └── FlexibleButton-v1.0.0/   # 开源按键驱动库 (短按/长按/多击)
├── Kconfig                       # 顶层 menuconfig 配置入口
├── SConscript                    # SCons 构建入口脚本
├── rtconfig.h                    # RT-Thread 内核配置头 (menuconfig 自动生成)
└── .config                       # menuconfig 配置快照
```

---

## 4. 驱动架构设计

### 4.1 分层架构

```
┌──────────────────────────────────────┐
│  应用层 (main.c / button.c)          │  ← 按键回调、呼吸灯
├──────────────────────────────────────┤
│  示例层 (ads1263_sample.c)           │  ← 10 项测试 + 6 个 MSH 命令
├──────────────────────────────────────┤
│  API 层 (ads1263.h)                  │  ← 位域结构体 + 完整函数接口
├──────────────────────────────────────┤
│  驱动层 (ads1263.c)                  │  ← SPI 收发、寄存器读写、校准、转换
├──────────────────────────────────────┤
│  RT-Thread SPI 框架 (drv_spi.c)     │  ← 总线管理、CS 控制、DMA
├──────────────────────────────────────┤
│  硬件层 (STM32H750 SPI1 + GPIO)     │  ← SCK/MISO/MOSI/CS/START/RESET/DRDY
└──────────────────────────────────────┘
```

### 4.2 寄存器抽象 —— 位域结构体

所有配置寄存器均定义为 C 位域结构体 (packed bit-field struct)，避免手动拼接位掩码的繁琐和出错风险：

```c
// MODE2 寄存器示例 (地址 0x05)
typedef struct {
    rt_uint8_t dr     : 4;   // 数据率选择 (0~15 → 2.5 ~ 38400 SPS)
    rt_uint8_t gain   : 3;   // PGA 增益 (0~5 → 1/2/4/8/16/32)
    rt_uint8_t bypass : 1;   // PGA 旁路 (0=启用, 1=旁路)
} ADS1263_MODE2_Register;

// 使用时直接赋值，无需运算：
ADS1263_MODE2_Register cfg = {0};
cfg.gain = ADS1263_GAIN_8;   // 增益 8 倍
cfg.dr   = ADS1263_DR_100;   // 100 SPS
ads1263_set_mode2(dev, &cfg);
```

支持位域配置的寄存器：`POWER` / `INTERFACE` / `MODE0` / `MODE1` / `MODE2` / `INPMUX` / `ADC2MUX` / `REFMUX` / `ADC2CFG`。

### 4.3 双模式数据采集

| 模式 | DRDY 引脚 | 原理 | 适用场景 |
|:---|:---|:---|:---|
| **中断模式** | 必需 (PA4) | GPIO 下降沿中断 → 释放信号量 → 线程读取 | 低延迟、确定性时序、低采样率 |
| **轮询模式** | 不需要 | 定时 SPI 读取 RDATA 命令 | 简化硬件 (少一根线)、非实时场景 |

两种模式通过 `ads1263_create()` 的 `drdy_pin` 参数切换：传入有效引脚号启用中断模式，传入 `-1` 启用轮询模式。

---

## 5. MSH 命令详解

| 命令 | 参数 | 功能说明 |
|:---|:---|:---|
| `ads1263_init` | 无 | 注册 SPI 设备 + 硬件复位 + 配置默认寄存器 → 返回设备句柄 |
| `ads1263_regs` | 无 | 打印全部 27 个寄存器：地址、原始值 (hex)、各字段分解说明 |
| `ads1263_sample` | 无 | 运行 10 项完整测试套件 (见第 10 节) |
| `ads1263_read_ain0` | 无 | AIN0 vs AINCOM 采集 500 次 (2.5 SPS)，10 点环形移动平均，VOFA+ FireWater 格式输出 |
| `ads1263_scan_ain` | 无 | 轮询 AIN0~AIN9 共 10 路 vs AINCOM (100 SPS)，50 轮循环，每轮一行 FireWater 格式输出 |
| `ads1263_deinit` | 无 | 释放 ADS1263 设备，归还 SPI 和 GPIO 资源 |

所有命令均可通过 MSH 串口终端交互执行，或通过 KEY1~KEY4 物理按键一键触发。

### 5.1 命令执行示例

6 个 MSH 命令均可通过串口终端输入执行，也可通过 KEY1~KEY4 物理按键一键触发。下面逐一介绍各按键按下的功能及对应输出效果。

---

#### KEY1 (PE0) — 初始化设备 → `ads1263_init`

**功能**：注册 ADS1263 到 SPI1 总线，硬件复位芯片，写入默认寄存器配置 (5 SPS / Gain=1 / Sinc1 / 内部基准)。

按下 KEY1 等效于在 MSH 终端输入 `ads1263_init`：

```
msh > ads1263_init
SPI device 'ads1263' registered on bus 'spi1'
ADS1263 initialized. Use 'ads1263_regs' to dump registers.
```

![KEY1 执行效果](local_packages/ads1263/doc/KEY1.png)

---

#### KEY2 (PE1) — 打印全部寄存器 → `ads1263_regs`

**功能**：通过 SPI RREG 命令逐一读取 ADS1263 全部 27 个寄存器，显示地址、原始值 (hex)、各位域分解含义。

按下 KEY2 等效于在 MSH 终端输入 `ads1263_regs`：

```
msh > ads1263_regs
============================================================================
  ADS1263 Register Dump (27 registers)
============================================================================
[0x00] ID         = 0x21  (DEV_ID=1, REV_ID=1)
[0x01] POWER      = 0x11  (INTREF=ON, VBIAS=OFF, RESET=OFF)
[0x02] INTERFACE  = 0x05  (TIMEOUT=ON, STATUS=OFF, CRC=CHECKSUM)
[0x03] MODE0      = 0x00  (REFREV=NORMAL, RUNMODE=CONTINUOUS, CHOP=OFF)
[0x04] MODE1      = 0x00  (FILTER=SINC1, SBADC=OFF)
[0x05] MODE2      = 0x20  (BYPASS=PGA_ENABLED, GAIN=1, DR=5 SPS)
[0x06] INPMUX     = 0x01  (MUXP=AIN0, MUXN=AINCOM)
[0x07] OFFSETCAL0 = 0x00  (OFC[7:0])
[0x08] OFFSETCAL1 = 0x00  (OFC[15:8])
[0x09] OFFSETCAL2 = 0x00  (OFC[23:16])
[0x0A] FULLSCAL0  = 0x00  (FSC[7:0])
[0x0B] FULLSCAL1  = 0x40  (FSC[15:8])
[0x0C] FULLSCAL2  = 0x00  (FSC[23:16])
[0x0D] GPIODIR    = 0x00  (GPIODIR=INPUT)
[0x0E] GPIOVAL    = 0x00  (GPIOVAL=LOW)
[0x0F] REFMUX     = 0x00  (RMUXP=INT, RMUXN=INT)
[0x10] OFFSETCALB0= 0x00  (OFC2[7:0])
[0x11] OFFSETCALB1= 0x00  (OFC2[15:8])
[0x12] OFFSETCALB2= 0x00  (OFC2[23:16])
[0x13] FULLSCALB0 = 0x00  (FSC2[7:0])
[0x14] FULLSCALB1 = 0x40  (FSC2[15:8])
[0x15] FULLSCALB2 = 0x00  (FSC2[23:16])
[0x16] ADC2CFG    = 0x00  (ADC2DR=2.5_SPS, ADC2GAIN=1, ADC2REF=INT)
[0x17] ADC2MUX    = 0x01  (ADC2MUXP=AIN0, ADC2MUXN=AINCOM)
[0x18] IDACMAG    = 0x00  (IDAC2MAG=OFF, IDAC1MAG=OFF)
[0x19] IDACMUX    = 0x00  (IDAC2MUX=AIN0, IDAC1MUX=AIN0)
[0x1A] TDACMAG    = 0x00  (TDACMAG=10_uA)
[0x1B] TDACMUX    = 0x00  (TDACMUX=AIN0)
============================================================================
```

![KEY2 寄存器 dump](local_packages/ads1263/doc/KEY2.png)

---

#### KEY3 (PE2) — 10 通道扫描 → `ads1263_scan_ain`

**功能**：轮询扫描 AIN0~AIN9 共 10 路模拟输入 (对 AINCOM)，采样率 100 SPS，循环 50 轮，每轮输出一行 FireWater 格式数据 (10 列逗号分隔电压值)。

按下 KEY3 等效于在 MSH 终端输入 `ads1263_scan_ain`：

```
msh > ads1263_scan_ain
0.000,0.000,1.650,0.000,0.000,0.000,0.000,0.000,0.000,0.000
0.000,0.000,1.651,0.000,0.000,0.000,0.000,0.000,0.000,0.000
...
```

**串口输出截图：**

![KEY3 10 通道扫描](local_packages/ads1263/doc/KEY3.png)

**VOFA+ 上位机波形显示：** 在 VOFA+ 中选择 FireWater 协议即可实时显示 10 通道电压波形。

![KEY3 VOFA+ 波形](local_packages/ads1263/doc/KEY3_1.png)

---

#### KEY4 (PE3) — AIN0 均值采集 → `ads1263_read_ain0`

**功能**：AIN0 vs AINCOM 差分采集 500 次 (2.5 SPS 低噪声模式)，每 10 个采样点计算一次环形移动平均，输出 FireWater 格式 3 列数据：原始码值、瞬时电压 (mV)、10 点滑动平均电压 (mV)。

按下 KEY4 等效于在 MSH 终端输入 `ads1263_read_ain0`：

```
msh > ads1263_read_ain0
1234567,0.735,0.735
1234568,0.735,0.735
1234565,0.735,0.735
...
```

**串口输出截图：**

![KEY4 均值采集](local_packages/ads1263/doc/KEY4.png)

**VOFA+ 上位机波形显示：** 3 列数据分别显示原始码值、瞬时电压、10 点滑动平均，可直观观察噪声抑制效果。

![KEY4 VOFA+ 波形](local_packages/ads1263/doc/KEY4_1.png)

---

## 6. API 参考

### 6.1 设备管理

| 函数 | 说明 |
|:---|:---|
| `ads1263_create(spi_name, rst, start, drdy)` | 创建并初始化设备，返回句柄 |
| `ads1263_destroy(dev)` | 销毁设备、释放 GPIO 中断和信号量 |
| `ads1263_hardware_reset(dev)` | RESET 引脚 300ms 低 → 300ms 高 硬件复位 |

### 6.2 寄存器配置

| 函数 | 对应寄存器 | 说明 |
|:---|:---|:---|
| `ads1263_set_power(dev, cfg)` | POWER (0x01) | 内部基准、偏置电压、软件复位 |
| `ads1263_set_interface(dev, cfg)` | INTERFACE (0x02) | SPI 超时、状态字节、CRC 校验 |
| `ads1263_set_mode0(dev, cfg)` | MODE0 (0x03) | 参考极性、转换模式、斩波、延时 |
| `ads1263_set_mode1(dev, cfg)` | MODE1 (0x04) | 数字滤波器选择、Sensor Bias |
| `ads1263_set_mode2(dev, cfg)` | MODE2 (0x05) | PGA 增益/旁路、ADC1 数据率 |
| `ads1263_set_inpmux(dev, cfg)` | INPMUX (0x06) | ADC1 正/负输入通道选择 |
| `ads1263_set_refmux(dev, cfg)` | REFMUX (0x0F) | ADC1 正/负基准电压源选择 |
| `ads1263_set_adc2cfg(dev, cfg)` | ADC2CFG (0x15) | ADC2 增益、基准、数据率 |
| `ads1263_set_adc2mux(dev, cfg)` | ADC2MUX (0x16) | ADC2 正/负输入通道选择 |

### 6.3 数据采集

| 函数 | 返回值 | 说明 |
|:---|:---|:---|
| `ads1263_read_adc(dev, adc)` | `uint32_t` | 通过 SPI 发送 RDATA 命令读取原始数据 |
| `ads1263_read_adc1_drdy(dev)` | `int32_t` | 阻塞等待 DRDY 中断 → 读取 ADC1 (符号扩展) |
| `ads1263_read_adc2_drdy(dev)` | `int32_t` | 阻塞等待 DRDY 中断 → 读取 ADC2 (符号扩展) |

### 6.4 数据转换

| 函数 | 说明 |
|:---|:---|
| `ads1263_digital_to_voltage(dev, adc, raw)` | 利用设备内部 vref 和增益配置，原始码值 → mV |
| `ads1263_raw_to_voltage(raw, adc, vref, gain)` | 独立转换函数，不依赖设备句柄，适合跨设备对比测试 |

转换公式：

```
ADC1: V(mV) = raw / (2^31 - 1) × Vref / Gain × 1000
ADC2: V(mV) = raw / (2^23 - 1) × Vref / Gain × 1000
```

> 注意：以上为简化公式 (单极性模型)。实际驱动使用二进制补码模型：ADC1 正满量程 = `0x7FFFFFFF`，负满量程 = `0x80000000`。

### 6.5 校准命令

| 命令 | 说明 | 适用场景 |
|:---|:---|:---|
| `ads1263_adc1_self_offset_cal(dev)` | ADC1 自偏移校准 (SFOCAL1) | 上电后或温度变化后 |
| `ads1263_adc1_sys_offset_cal(dev)` | ADC1 系统偏移校准 (SYOCAL1) | 输入短接至系统零点 |
| `ads1263_adc1_sys_gain_cal(dev)` | ADC1 系统增益校准 (SYGCAL1) | 输入接已知满量程信号 |
| `ads1263_adc2_self_offset_cal(dev)` | ADC2 自偏移校准 (SFOCAL2) | ADC2 上电后校准 |
| `ads1263_adc2_sys_offset_cal(dev)` | ADC2 系统偏移校准 (SYOCAL2) | ADC2 零点校准 |
| `ads1263_adc2_sys_gain_cal(dev)` | ADC2 系统增益校准 (SYGCAL2) | ADC2 增益校准 |

### 6.6 辅助函数

| 函数 | 说明 |
|:---|:---|
| `ads1263_read_id(dev)` | 读取 ID 寄存器 (DEV_ID + REV_ID) |
| `ads1263_read_register(dev, addr)` | 通过 RREG 命令读取单个寄存器 |
| `ads1263_write_register_raw(dev, addr, data)` | 通过 WREG 命令写入单个寄存器 |
| `ads1263_dump_registers(dev)` | 终端打印全部 27 个寄存器及位域分解 |
| `ads1263_nop(dev)` | 发送 NOP 命令 (可用于唤醒/保持 SPI 通信) |
| `ads1263_reset_command(dev)` | 发送软件 RESET 命令 |

### 6.7 转换控制

| 函数 | 说明 |
|:---|:---|
| `ads1263_start_adc(dev, adc)` | 启动指定 ADC 转换 (优先使用 START 引脚) |
| `ads1263_stop_adc(dev, adc)` | 停止指定 ADC 转换 |
| `ads1263_start_adc_pin(dev)` | 直接拉高 START 引脚 (同步启动 ADC1+ADC2) |
| `ads1263_stop_adc_pin(dev)` | 直接拉低 START 引脚 |

---

## 7. 按键功能

4 个实体按键通过 FlexibleButton 库驱动，10ms 轮询 + 3 tick 消抖 + 短按识别：

| 按键 | GPIO | 触发命令 | 状态显示 |
|:---|:---|:---|:---|
| KEY1 | PE0 | `ads1263_init_cmd()` | 初始化设备 / 报告已初始化 |
| KEY2 | PE1 | `ads1263_regs_cmd()` | 全部 27 寄存器 → 串口输出 |
| KEY3 | PE2 | `ads1263_scan_ain()` | 10 通道扫描 → VOFA+ 波形可视化 |
| KEY4 | PE3 | `ads1263_read_ain0()` | AIN0 均值采集 → VOFA+ 单通道波形 |

其中 KEY3 和 KEY4 的输出兼容 **VOFA+ FireWater** 格式 (逗号分隔、`\n` 结尾)，可在 VOFA+ 中实时显示多通道电压波形和时间序列。

---

## 8. VOFA+ 上位机集成

### 8.1 什么是 VOFA+

[VOFA+](https://www.vofa.plus/) 是一款免费串口数据可视化工具，支持多种数据协议，其中 FireWater 是最简单的流式数据格式：

```
# FireWater 格式：逗号分隔的数值，\n 结尾，每个数值对应一个通道
raw_code,voltage_mV,moving_avg\n
```

### 8.2 配置方法

1. VOFA+ 选择协议类型为 **FireWater**
2. 串口参数：与 RT-Thread finsh 端口一致 (通常 115200/8N1)
3. KEY3/KEY4 或对应 MSH 命令输出的数据自动在 VOFA+ 中绘制波形

### 8.3 输出通道定义

**`ads1263_read_ain0`** 输出 3 个数据列：

| 列 | 含义 | 典型范围 |
|:---|:---|:---|
| Ch1 | ADC 原始码值 (int32) | -2^31 ~ +2^31 |
| Ch2 | 换算电压 (mV) | 取决于输入和增益 |
| Ch3 | 10 点滑动平均电压 (mV) | 瞬时噪声约 0.001 mV |

**`ads1263_scan_ain`** 输出 10 个数据列 (每个通道换算电压)：

| Ch1 | Ch2 | Ch3 | ... | Ch10 |
|:---|:---|:---|:---|:---|
| AIN0 | AIN1 | AIN2 | ... | AIN9 |

---

## 9. 编译与运行

### 9.1 环境要求

| 组件 | 版本 | 说明 |
|:---|:---|:---|
| RT-Thread Studio | ≥ 2.2.0 | IDE 集成开发环境 |
| RT-Thread | ≥ 5.0.0 | 操作系统内核 |
| STM32H750 HAL | CubeMX 生成 | 硬件抽象层 |
| 编译器 | ARM GCC 10.3+ | SCons 构建系统 |

### 9.2 配置步骤

1. 在 RT-Thread Studio 中打开项目
2. 打开 RT-Thread Settings (menuconfig 图形界面)：
   - 勾选 **`PKG_USING_ADS1263`** → ADS1263 驱动
   - 勾选 **`ADS1263_USING_SAMPLES`** → 测试示例 (含 MSH 命令)
   - 确保 **`PKG_USING_FLEXIBLE_BUTTON`** 已勾选 → 按键库
3. 确认 `board.h` 中已定义 `BSP_USING_SPI1`
4. 编译 → 下载 → 复位

### 9.3 启动流程

设备上电后依次执行：
1. **main()** → RGB LED 呼吸灯 (PE4:蓝, PE5:绿, PE6:红)
2. **INIT_APP_EXPORT** → `button_init()` 初始化 4 键按键 + 扫描线程
3. **MSH 控制台就绪** → 可输入命令控制 ADS1263

### 9.4 典型操作流程

```
msh > ads1263_init          # 1. 初始化设备
msh > ads1263_regs          # 2. 查看当前寄存器配置
msh > ads1263_scan_ain      # 3. 多通道扫描 (打开 VOFA+ 观察波形)
msh > ads1263_read_ain0     # 4. AIN0 长时间采集 + 环形均值
msh > ads1263_sample        # 5. 运行完整测试套件
msh > ads1263_deinit        # 6. 释放设备资源
```

---

## 10. 测试套件说明

`ads1263_sample` 命令自动运行 10 项测试，每项测试独立配置、独立执行：

| 测试 | 名称 | 测试内容 | 验证点 |
|:---|:---|:---|:---|
| 1 | **寄存器读写** | 读取 ID/POWER/INTERFACE/MODE2 寄存器 | SPI 通信正常 |
| 2 | **ADC1 DRDY 中断** | 配置 AIN0+/AIN1-，20 SPS，DRDY 中断读取 10 次 | 中断采集链路正常 |
| 3 | **ADC1 轮询** | 同上配置，SPI 轮询读取 3 次 | 无 DRDY 引脚场景可用 |
| 4 | **ADC2 读取** | AIN2+/AIN3-，10 SPS，Gain=1，读取 10 次 | 辅助 ADC 正常 |
| 5 | **内部温度传感器** | 使能内部基准，MUX=温度传感器，5 SPS，读取 3 次 | 芯片温度监控可用 |
| 6 | **PGA 增益扫描** | 遍历 Gain 1/2/4/8/16/32，AIN0+/AIN1- | PGA 各级正常 |
| 7 | **数据率扫描** | 遍历 5/20/100/400/1.2k/2.4k SPS | 所有采样率正常 |
| 8 | **连续数据记录** | 启动 logger 线程，DRDY 中断连续读取 3 秒 (20 SPS, ~60 次) | RTOS 线程间协作正常 |
| 9 | **码值转换数学** | 零/半量程/正满/负满 四种典型码值 → 电压插值验证 | 转换算法正确 |
| 10 | **校准命令** | 执行 ADC1+ADC2 自偏移校准 | 校准指令正常发送 |

测试完成后设备保持活动状态，可继续执行 `ads1263_regs` 等命令查看寄存器。

---

## 11. 典型应用场景

### 11.1 称重传感器 (Load Cell)

- 使用 **ADS1263_GAIN_32~128** 对 mV 级桥路信号进行放大
- **10 SPS** 低采样率 + **Sinc4 滤波器** 获得 50/60 Hz 工频最佳抑制
- 启用 **斩波模式** (CHOP) 消除失调漂移
- 内部温度传感器补偿温漂

### 11.2 热电偶 (Thermocouple)

- ADC1 采集热电偶电压 (μV 级)，ADC2 采集冷端 (CJC) 电压
- **FIR 滤波器** 提供最平坦的通带响应
- IDAC 电流源用于断线检测

### 11.3 多通道数据采集系统

- `ads1263_scan_ain` 可扫描 10 路模拟量
- VOFA+ 实时显示 10 通道波形，适合传感器阵列调试
- 100 SPS 刷新率满足多数工业传感器采样需求

### 11.4 精密电压/电流测量

- 外部精密基准 (如 REF5025) 替代内部基准提升精度
- 差分测量消除共模干扰
- 环形移动平均降噪，适合慢变信号长时间监测

---

## 12. 常见问题排查

### Q1: 初始化失败，打印 "SPI device attach failed"

**原因**：SPI 总线未在 board.h 中使能，或引脚冲突。

**解决**：确认 `board.h` 中存在 `#define BSP_USING_SPI1`，且 PA5/PA6/PA7 未被其他外设占用。

### Q2: 读取的寄存器值不对 (如 ID=0x00 或 0xFF)

**原因**：SPI 模式不匹配或接线错误。ADS1263 要求 Mode 1 (CPOL=0, CPHA=1)。

**解决**：检查 `drv_spi.c` 中 SPI1 的 CPOL/CPHA 配置，确认 MISO/MOSI 无交叉。

### Q3: 电压值异常跳变

**原因**：电源噪声、地弹、或输入悬空。

**解决**：
- AVDD 加 10 μF + 0.1 μF 去耦
- 未使用的模拟输入接地 (不要悬空)
- 降低采样率 + 启用 Sinc4 滤波器
- 检查 AVSS 和 DGND 是否单点接地

### Q4: DRDY 读取阻塞不返回

**原因**：DRDY 引脚中断未触发或引脚号错误。

**解决**：确认 PA4 物理连接到 ADS1263 Pin 14 (DRDY)，非 Pin 13 (DOUT/DRDY)。检查 GPIO 中断配置。

### Q5: VOFA+ 无波形显示

**原因**：协议类型未选 FireWater 或串口参数不匹配。

**解决**：VOFA+ 选择 FireWater 协议，串口波特率与 finsh 一致。

---

## 13. 二次开发指南

### 13.1 移植到其他 MCU

本驱动的 SPI 通信层对 RT-Thread 标准 SPI 框架的依赖仅限于：
- `rt_spi_transfer_message()` — SPI 消息传输
- `rt_hw_spi_device_attach()` — SPI 设备注册
- GPIO 操作：`rt_pin_mode()`, `rt_pin_write()`, `rt_pin_attach_irq()`

移植到其他 MCU 时，只需保证上述 API 可用即可。ADS1263 芯片驱动核心 (寄存器定义、校准逻辑、转换公式) 完全平台无关。

### 13.2 修改默认配置

在 `ads1263.c` 的 `ads1263_create()` 函数末尾 (L570~590) 可修改上电默认寄存器值：

- **默认数据率**：5 SPS (低噪声，适合精密测量) → 按需改为 20/100/400 SPS
- **默认增益**：1 → 按需改为 2/4/8/16/32
- **默认基准**：内部 2.5V → 可改为外部基准
- **默认滤波器**：Sinc1 → 推荐改为 Sinc4 (更好的 50/60 Hz 抑制)

### 13.3 添加自定义扫描通道

参照 `ads1263_scan_ain()` 的实现，修改 `mux_table[]` 数组即可添加/删除通道：

```c
const rt_uint8_t mux_table[] = {
    ADS1263_MUX_AIN0,   // 你要扫描的通道列表
    ADS1263_MUX_AIN3,
    ADS1263_MUX_AIN7,
    // ...
};
```


### 仅允许学习和非商业用途。禁止用于商业产品。