# 2026-12-26 标准结构重构追溯报告

分支：`firmware-standard-refactor-2026-12-26`（基于 `origin/main`）。

目标：在不改变固件行为的前提下，把逆向还原产物整理为符合常规嵌入式 C 工程惯例的
目录、文件、符号、类型、常量和代码风格；原始 `LPC1765.bin`、反汇编证据和历史文档保持只读。

## 1. 文件与模块映射

| 原文件 | 新文件/模块 |
|---|---|
| `firmware/src/01_startup.c` | `src/system/clock.c`（SystemInit）、`src/drivers/watchdog.c`、`src/system/system_tick.c`、`src/system/delay.c`、`src/app/main.c` |
| `firmware/src/02_lcd_display.c` | `src/drivers/lcd.c` |
| `firmware/src/03_input_debounce.c` | `src/app/input.c`；GPIO 初始化/读取迁入 `src/bsp/gpio.c` |
| `firmware/src/04_i2c.c` | `src/drivers/i2c.c` |
| `firmware/src/05_adc.c` | `src/drivers/adc.c` |
| `firmware/src/06_frequency_adjust.c` | `src/app/frequency_adjust.c` |
| `firmware/src/06_param_system.c` | `src/app/parameters.c` |
| `firmware/src/07_state_machine.c` | `src/app/ui_state_machine.c` |
| `firmware/src/08_modbus_dispatch.c` | `src/protocol/modbus_server.c` |
| `firmware/src/08_uart3_modbus.c` | `src/drivers/uart3.c`、`src/protocol/crc16.c`、`src/protocol/modbus_registers.c` |
| `firmware/src/08_uart3_receive.c` | 合并入 `src/drivers/uart3.c` |
| `firmware/src/09_output_stage.c` | `src/app/output_stage.c`；引脚/定时器/EINT 初始化与 GPIO 控制迁入 `src/bsp/gpio.c`、`src/drivers/timer.c`、`src/drivers/exti.c`；LCD 扫描迁入 `src/drivers/lcd_scan.c` |
| `firmware/src/10_relay_led.c` | 合并入 `src/bsp/gpio.c` |
| `firmware/src/11_auth.c` / `12_closed_loop.c` / `14_language.c` | `src/app/auth.c` / `closed_loop.c` / `language.c` |
| `firmware/src/13_gpio_init.c` | `src/bsp/gpio.c`、`src/bsp/nvic.c` |
| `firmware/src/15_language_strings.c` | `src/app/language_strings_en.c` |
| `firmware/src/strpool.c` | `generated/ui_strings_zh_gbk.c`（由 `tools/generation/generate_string_pool.py` 生成） |
| `firmware/src/crc16_table.c` | `generated/crc16_tables.c`（表名按实际高/低结果字节语义订正） |
| `firmware/inc/reg.h` | `include/bsp/lpc1765_regs.h` |
| `firmware/inc/firmware_state.h` + `firmware_parameters.h` | 合并为 `include/memory/firmware_memory_map.h` |
| `firmware/inc/firmware_display_strings.h` | `include/app/ui_strings.h`（宏前缀 `UI_STR_*`） |
| `firmware/inc/firmware_input_pins.h` | `include/bsp/board_pins.h` |
| `firmware/inc/firmware_types.h` + `input_events.h` | `include/common/types.h` |
| `firmware/inc/consts.h` | `include/common/constants.h` |
| `firmware/inc/firmware_language.h` | `include/app/language.h` |
| `firmware/inc/firmware_api.h` | 按职责拆分到各模块头文件 |
| `firmware/inc/types.h` | 移除空壳聚合头 |
| `firmware/startup.s` / `data_image.s` / `lpc1765.ld` | `startup/startup_lpc1765.s` / `startup/data_image.s` / `linker/lpc1765.ld` |
| `firmware/{firmware.elf,bin,hex,map}` | `firmware/build/firmware.{elf,bin,hex,map}` |

## 2. 主要符号重命名

| 类别 | 变更 |
|---|---|
| 系统/看门狗/延时 | `wdt_init→watchdog_init`、`wd_feed→watchdog_feed`、`long_delay→delay_startup_settle`、`Delay→delay_busy_loops` |
| 显示 | `disp_*→display_*`、`lcd_ctrl_line→lcd_backlight_set`、`lcd_data_byte→lcd_write_data_byte`、`gpio1_init→lcd_gpio_init` |
| 输入 | `input_scan_state→input_scan`、`scan_run_stop→input_scan_run_stop`、`debounce_pXX→input_debounce_pXX`、`chk_p02_p03→input_check_interlock`、`gpio0_input_init→input_gpio0_init`、`read_input_p02→input_read_p02` |
| 参数/状态机 | `load_config→parameters_load_config`、`param_sync_live_to_eeprom→parameters_sync_to_eeprom`、`state_machine→ui_state_machine_process`、页面/绘制辅助函数统一 `ui_*` |
| 通信 | `modbus_dispatch→modbus_process_frame`、`modbus_read_reg→modbus_read_register`、`modbus_write_multi→modbus_write_registers`、`crc16→crc16_compute`、`strpool_map→ui_string_resolve` |
| 输出/板级 | `output_stage` 保持模块入口名；`run_stop_preset→output_run_stop_preset`、`pin_config→board_pins_configure`、`gpio_outputs_set→board_outputs_set_safe`、`fio*_ctrl/out_relay_*→bsp_gpio_pX_YY_set` |
| 闭环 | `closed_loop_integral→closed_loop_compute_pid`、`closed_loop_wrapper→closed_loop_compute_throttled` |
| 类型 | `KeyCode→key_code_t`、`UiScreenId→ui_screen_id_t`、`ControlMode→control_mode_t`、`StartMode→start_mode_t`、`FeedbackMode→feedback_mode_t`、`ParityMode→parity_setting_t`、`RunState→run_state_t`、`OutputState→output_state_t`、`FaultFlags→fault_flags_t`、`EepromParameterDescriptor→eeprom_parameter_desc_t`、`ModbusRegisterDescriptor→modbus_register_desc_t` 等 |
| 枚举 | `parity_setting_t` 订正为 `COMM_PARITY_EVEN=0 / ODD=1 / NONE=2 / STOP=3`，与页面选项和串口语义一致 |
| 常量 | `ANGLE_FULL→OUTPUT_ANGLE_FULL_DEG`、`ANGLE_SCALE→OUTPUT_ANGLE_SCALE_X100`、`TRIG_PERIOD→OUTPUT_TRIGGER_PERIOD`、`EEPROM_MAGIC_U/f→EEPROM_MAGIC_BANK_A/B` 等 |
| 字符串 | `DISPLAY_*→UI_STR_*`；订正 `UI_STR_CONTROL_MODE_VOLTAGE/CURRENT` 两个名称与显示值交换的问题 |
| 生成表 | `crc16_hi_tbl/lo_tbl→crc16_low_result_table/high_result_table`；`strpool_blob/clusters/...→ui_gbk_blob/clusters/...` |

## 3. 地址映射整理

- `firmware_memory_map.h` 中 490 个指针式状态宏统一改为 `volatile` 左值宏：
  `#define name (*(volatile uintN_t *)0xADDRu)`；需要地址时使用 `&name`。
- 保留数组/缓冲区/只读表指针宏（如 `adc_samples_*`、`password_part_*`、`*_buffer`、`*_table`），
  并保留原始访问宽度和地址。
- 函数参数、局部变量同步改为语义化名称（如 `rd_lo/rd_hi→read_low/read_high`、
  `p_pid→pid_work_ptr`、`byte_val→byte_value`、`str_addr→string_address`、`col→column`）。

## 4. 构建与测试组织

- 构建脚本统一从 `firmware/src/**/*.c` 与 `firmware/generated/*.c` 收集源文件，产物输出到
  `firmware/build/`；`Makefile`、`build.sh`、`build.ps1` 共用 `compiler_flags.txt`。
- `test/` 按测试类型分层（等价性/静态/支持模块），构建与验证入口同步更新。
- 活动源码按 `.clang-format` 统一格式；文件头仅保留模块职责，不再保留反编译过程日志。
- 原始证据、反汇编、备份和历史文档未删除、未改写行为语义。

## 5. 验证记录

- 构建：`cd firmware && bash build.sh` → 零警告；`text 63860 / data 0 / bss 2192`，
  `firmware/build/firmware.bin` 64420 B，SHA-256
  `aaf87de6a75aaac6090a600d97bf75e3e862acbe5e936dd3e70bac690f63842e`。
- 完整离线回归：`python test/run_tests.py` → `test/equivalence/` 79 项 +
  `test/static/` 5 项，共 84/84 模块通过（`test_audit_round1/2_contracts.py` 为原
  `test_audit_fixes*/_2.py` 更名）。
- 原 BIN A/B：`python tools/verification/verify_firmware_equivalence.py` → 全 PASS。
- 软件门禁：`python tools/verification/run_software_gates.py --extended` → PASS
  （日志与 manifest 在 `tmp/software_gates/`；含回归、原 BIN A/B、菜单文案、背光超时、
  启动适配、负向注入与扩展事件序列）。
- 地址/读宽/字符串专项工具：`verify_readwidth_all.py` 无读宽不一致；
  `verify_strpool.py` 全部 PASS；`verify_periph_xref.py` 无 C-only 地址。
- 说明：为兼容 Unicorn 2.1.4 对条件执行（IT 块）函数返回时的采样缺陷，`src/bsp/gpio.c`
  的引脚置位/清零辅助函数采用显式分支；硬件访问序列与原固件一致。
- 本批未烧写、未实机验证（按方案范围）。
