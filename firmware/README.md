# firmware — LPC1765FBD100 固件工程

本目录保存 PC6M-10 三相 SCR 控制板 LPC1765 的可编译固件源码。固件基于原始
`../LPC1765.bin` 逆向还原，当前结构按标准嵌入式 C 工程分层整理，行为等价性由
`test/` 与 `tools/verification/` 的原 BIN A/B 验证保障。

## 目录结构

```text
firmware/
├── build.sh / build.ps1 / Makefile   构建入口（产物写入 build/）
├── compiler_flags.txt                共用编译选项
├── linker/lpc1765.ld                 Flash/SRAM/CRP 链接布局
├── startup/                          启动向量、Reset_Handler、SRAM 镜像
├── assets/ram_data_image.bin         原固件 SRAM0 初始镜像
├── include/
│   ├── bsp/                          LPC1765 寄存器、板级 GPIO/引脚
│   ├── common/                       公共类型与领域常量
│   ├── memory/                       固定 SRAM/外设状态地址映射
│   ├── system/                       时钟、看门狗、系统节拍、延时
│   ├── drivers/                      LCD、I2C、ADC、UART3、TIMER/EINT
│   ├── protocol/                     CRC16、Modbus RTU
│   └── app/                          输入、菜单、参数、输出级、闭环、认证、语言
├── src/                              对应模块实现
├── generated/                        生成代码（字符串池、CRC 查表）
└── build/                            构建产物（不入库）
```

## 构建

要求 Arm GNU Toolchain 14.2.Rel1（`arm-none-eabi-gcc`）。Git Bash / Linux：

```bash
cd firmware
bash build.sh
```

Windows PowerShell：

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File firmware/build.ps1
```

产物：`firmware/build/firmware.elf`、`firmware.hex`、`firmware.bin`、`firmware.map`。
要求零编译警告。

## 测试与验证

在仓库根目录执行：

```bash
python test/run_tests.py
python tools/verification/verify_firmware_equivalence.py
python tools/verification/run_software_gates.py --extended
```

- `run_tests.py` 递归运行全部离线测试（静态检查 + Unicorn 执行级 A/B 差分）。
- `verify_firmware_equivalence.py` 直接加载原始 `LPC1765.bin` 与新 ELF 做关键函数 A/B。
- 修改固件源码后必须运行完整回归和原 BIN A/B；未经授权不烧写硬件。

## 规范

- 编码与命名规范：`../docs/project/CODING_STANDARD.md`
- 架构与模块职责：`../docs/project/ARCHITECTURE.md`
- 本次重构映射与验证记录：`../docs/project/REFACTOR_TRACEABILITY_2026-12-26.md`
- 原始逆向证据与历史分析保留在 `../evidence/` 与 `../docs/`，不作为当前构建输入。
