# PC6M-10 固件架构与目录结构

## 1. 分层

```text
firmware/
├── build.sh / build.ps1 / Makefile  统一构建入口
├── compiler_flags.txt               统一编译选项
├── linker/lpc1765.ld                Flash/SRAM/CRP 链接布局
├── startup/                         向量表、复位入口、SRAM .data 初始镜像
├── assets/ram_data_image.bin        原固件 SRAM0 初始镜像（只读资产）
├── include/
│   ├── bsp/                         LPC1765 寄存器、GPIO、板级引脚
│   ├── common/                      公共类型、领域枚举、常量
│   ├── memory/                      固定 SRAM/外设状态地址映射（唯一映射头）
│   ├── system/                      时钟、看门狗、节拍、延时
│   ├── drivers/                     LCD、I2C、ADC、UART3、定时器、外部中断
│   ├── protocol/                    CRC16、Modbus RTU
│   └── app/                         输入、菜单、参数、输出级、闭环、认证、语言
├── src/                             与 include/ 对应的模块实现
├── generated/                       自动生成的字符串池与查表数据
└── build/                           构建产物：firmware.elf/.hex/.bin/.map
```

## 2. 模块职责

| 模块 | 职责 |
|---|---|
| `src/system/clock.c` | `SystemInit()`：主晶振、PLL0/PLL1、外设时钟树 |
| `src/drivers/watchdog.c`、`src/system/system_tick.c`、`src/system/delay.c` | 看门狗、TIMER0 系统节拍、延时 |
| `src/app/main.c` | 启动初始化序列与主循环调度 |
| `src/bsp/gpio.c`、`src/bsp/nvic.c` | 板级 GPIO 引脚配置、输入读取、继电器/状态灯/外设引脚、NVIC |
| `src/drivers/lcd.c`、`src/drivers/lcd_scan.c` | 12864 LCD 显示渲染与 TIMER1 动态扫描 |
| `src/drivers/i2c.c` | GPIO 模拟 I2C 与 AT24C02C 寄存器读写 |
| `src/drivers/adc.c` | ADC0 初始化、通道扫描与平均换算 |
| `src/drivers/uart3.c` | UART3 初始化、收发中断、超时监控与帧组装 |
| `src/protocol/crc16.c`、`src/protocol/modbus_registers.c`、`src/protocol/modbus_server.c` | CRC16、寄存器表、Modbus RTU 帧处理 |
| `src/app/input.c` | 面板/端子输入扫描、去抖与联锁检查 |
| `src/app/ui_state_machine.c` | 人机界面状态机与页面处理 |
| `src/app/parameters.c` | EEPROM 参数加载与 live→EEPROM 同步 |
| `src/app/output_stage.c` | SCR 输出级、保护、软起停、停机斜坡与 EINT/TIMER ISR |
| `src/app/closed_loop.c` | 分段增益 PID 计算与节流重算 |
| `src/app/auth.c`、`src/app/frequency_adjust.c`、`src/app/language*.c` | 认证、频率微调、界面语言与文字表 |
| `generated/` | `ui_strings_zh_gbk.c`（生成字符串池）、`crc16_tables.c`（原固件查表） |

## 3. 等价性边界

- `firmware/include/memory/firmware_memory_map.h` 保存所有固定 SRAM 状态地址与访问宽度；
  地址来源与逐条证据保留在 `evidence/reverse/` 和 `docs/analysis/`。
- 启动顺序、中断向量、寄存器访问宽度、读改写顺序和关键时序以原始 `LPC1765.bin` 为准；
  所有重构提交都必须通过完整测试和 A/B 差分验证。
- `generated/` 中的代码由 `tools/generation/generate_string_pool.py` 生成，禁止手工修改；
  生成数据改变必须重新运行专项测试。

## 4. 构建与验证入口

```bash
cd firmware && bash build.sh
python test/run_tests.py
python tools/verification/verify_firmware_equivalence.py
python tools/verification/run_software_gates.py --extended
```

详细规范见 `docs/project/CODING_STANDARD.md`，重构映射与过程见
`docs/project/REFACTOR_TRACEABILITY_2026-12-26.md`。
