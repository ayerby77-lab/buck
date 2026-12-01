# Buck 降压电源

本仓库收录 Buck 降压电源的 PCB 设计和 STM32 控制固件。

| 目录 | 内容 | 工具 |
| --- | --- | --- |
| [hardware/](hardware/) | BUCK_PLUS223 设计，含两页原理图、一块 PCB 和工程库，保存于 2026-03-11 | 嘉立创 EDA 专业版 |
| [firmware/](firmware/) | STM32F103C8 固件，含应用源码、OLED 驱动、HAL/CMSIS 和工程配置 | Keil MDK、STM32CubeMX |

## 打开工程

- 硬件：在嘉立创 EDA 专业版导入 `hardware/BUCK_PLUS223.epro`，查看原理图和 PCB。
- 固件：在 Keil MDK 打开 [BUCK.uvprojx](firmware/MDK-ARM/BUCK.uvprojx)，从 [main.c](firmware/Core/Src/main.c) 查看应用入口。引脚与外设配置见 [BUCK.ioc](firmware/BUCK.ioc)，调试说明见 [TEST_GUIDE.md](firmware/TEST_GUIDE.md)。

PCB 来自 EDA 恢复快照，固件来自 2025-11-14 更新的桌面工程。两者的引脚映射、编译和板级联调状态尚待验证。
