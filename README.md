# 明纬杯可调直流电源

本项目采用 Buck 降压拓扑和 STM32F103C8T6 控制器，实现可调直流输出。仓库包含嘉立创 EDA 专业版 PCB 工程和 STM32 固件。PCB 与固件已完成引脚核对、固件编译和板级联调。

## 系统设计

- **功率级**由前端整流滤波提供直流输入。Buck 功率级通过 PWM 驱动 MOSFET，配合储能电感和输出滤波电容实现降压。
- **反馈控制**通过 ADC 采集输出电压、电流等信号，利用反馈调节输出。设计报告介绍了电压采样的卡尔曼滤波方法。
- **人机交互与保护**通过按键调节参数，通过 OLED 查看输出状态。报告介绍了过压、过流、过温和短路保护方案。

## 设计指标与测试记录

《明纬杯可调直流电源设计报告》将 0–30 V、0–5 A 列为整机设计目标，硬件章节另描述了 1–24 V 的 Buck 功率级。报告记录的样机测试结果包括 0.03%–0.05% 的稳压精度、32 mV 的输出纹波和 72 μs 的短路保护响应时间。

## 仓库结构

| 目录 | 内容 | 工具 |
| --- | --- | --- |
| [hardware/](hardware/) | BUCK_PLUS223 设计，含两页原理图、一块 PCB 和工程库 | 嘉立创 EDA 专业版 |
| [firmware/](firmware/) | STM32F103C8 固件，含应用源码、OLED 驱动、HAL/CMSIS 和工程配置 | Keil MDK、STM32CubeMX |

## 打开工程

- 硬件：在嘉立创 EDA 专业版导入 `hardware/BUCK_PLUS223.epro`，查看原理图和 PCB。
- 固件：在 Keil MDK 打开 [BUCK.uvprojx](firmware/MDK-ARM/BUCK.uvprojx)，从 [main.c](firmware/Core/Src/main.c) 查看应用入口。引脚与外设配置见 [BUCK.ioc](firmware/BUCK.ioc)，调试说明见 [TEST_GUIDE.md](firmware/TEST_GUIDE.md)。
