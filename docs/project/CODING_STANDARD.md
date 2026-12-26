# PC6M-10 固件编码规范

适用范围：`firmware/include/`、`firmware/src/`、`firmware/generated/` 中的活动源码，
以及 `test/`、`tools/` 中与固件接口直接相关的脚本。

参考标准：CMSIS-Core 命名约定（启动、系统初始化与中断入口）、BARR-C:2018（模块前缀、
文件组织与命名）、MISRA C:2012 的标识符/宏约束思想；格式以仓库 `.clang-format` 为准。

## 1. 目录与模块

- `firmware/include/bsp/`：LPC1765 寄存器、板级 GPIO 与引脚定义。
- `firmware/include/common/`、`firmware/src/common/`：公共类型、领域枚举、常量。
- `firmware/include/memory/`：固定 SRAM 状态地址映射（唯一地址映射头）。
- `firmware/include/{drivers,protocol,system,app}/` 与对应 `src/`：驱动、协议、系统服务和业务模块。
- `firmware/generated/`：生成代码（字符串池、CRC 查表），由生成脚本维护，不手工改。
- 一个模块一个 `.c` 文件和同名 `.h` 头文件；文件名使用小写 `snake_case`，不带数字前缀。
- 文件职责必须与文件名一致；公共接口按模块拆分，禁止恢复“集中声明所有函数”的总头文件。

## 2. 命名

| 对象 | 规则 | 示例 |
|---|---|---|
| 文件/目录 | 小写 `snake_case` | `ui_state_machine.c`、`language_strings_en.c` |
| 公共函数 | `模块前缀_动作_对象()` | `display_draw_string()`、`modbus_process_frame()` |
| 模块内部函数 | `static` + 同前缀；不导出时不得出现在头文件 | `uart3_select_baud_divisor()` |
| CMSIS 固定名 | 保持 CMSIS 约定 | `SystemInit()`、`TIMER0_IRQHandler()`、`main()` |
| 类型 | 小写 `snake_case` + `_t` | `key_code_t`、`eeprom_parameter_desc_t` |
| 枚举值/常量宏 | 全大写 + 语义前缀；常量带单位/含义 | `KEY_CONFIRM`、`OUTPUT_ANGLE_FULL_DEG` |
| 局部变量 | 语义化小写 `snake_case`，禁止 `ptr`/`val`/`col`/`ch` 等通用短名 | `read_low`、`string_address`、`column` |
| 地址映射宏 | 小写语义名，值是 `volatile` 左值 | `parameter_control_mode` |

## 3. 地址映射与硬件访问

- 固定 SRAM/外设地址统一在 `firmware/include/memory/firmware_memory_map.h` 定义，
  每个宏都是 `volatile` 左值：`#define name (*(volatile uintN_t *)0xADDRu)`。
- 需要指针时使用 `&name`；禁止新增 `_ptr` 值宏与值宏成对出现。
- 数组、缓冲区、只读表使用显式的指针基址宏，并在注释中注明数组属性。
- 物理寄存器通过 `firmware/include/bsp/lpc1765_regs.h` 的结构体/宏访问；业务代码不出现裸地址。
- 任何重构不得改变访问宽度、`volatile`、读改写顺序、有符号/无符号比较和整数截断语义。

## 4. 枚举、常量与字符串

- 枚举类型统一 `_t` 后缀；枚举值语义必须与页面显示、硬件寄存器语义一致。
- 禁止在业务代码中新增裸魔数；列号、超时、量程、串口分频等使用命名常量。
- 显示字符串地址统一在 `firmware/include/app/ui_strings.h` 以 `UI_STR_*` 命名；
  英文表由 `src/app/language_strings_en.c` 维护，中文 GBK 池由生成脚本生成。
- 修改字符串内容或地址后必须重新生成 `generated/ui_strings_zh_gbk.c`（如适用）并通过双语专项测试。

## 5. 注释与格式

- 文件头只写职责、接口约束和必要的等价性说明；不记录反编译阶段、日期、原 BIN 指令地址等过程日志。
- 需要追溯原地址/指令证据时，在注释中链接 `docs/` 或 `evidence/reverse/` 文档，
  不把逆向过程复制进活动源码。
- 统一使用 `.clang-format` 格式化 `firmware/src` 与 `firmware/include`；生成文件由生成脚本保证格式。
- 编译要求零警告（`firmware/compiler_flags.txt`）；禁止恢复已清理的警告抑制项。

## 6. 修改与验证

- 任何业务/地址/接口修改都必须以原始 `LPC1765.bin` 做 A/B 执行级验证，不能只依赖编译或手写模型。
- 修改后至少运行：`bash firmware/build.sh`、`python test/run_tests.py`、
  `python tools/verification/verify_firmware_equivalence.py`；
  合并前运行 `python tools/verification/run_software_gates.py --extended`。
- 未经明确授权，不执行硬件烧写或实机操作；原始 BIN、反汇编证据和历史文档保持只读。
