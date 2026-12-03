# PC6M-10 双语菜单固件（2026-12-01）

## 分支与范围

- 基线：`firmware-menu-display-2026-11-13`
- 新分支：`firmware-bilingual-menu-2026-12-01`
- 参考实现：旧分支 `firmware-bilingual-ui-2026-09-19`（仅作实现方式参考）
- 中英对照参考：`D:\code\LPC1765FBD100\交付_语言选择固件补丁_旧版_20261201_0927`
  - 未采用其“开屏页选择语言”方案；
  - 语言选择按旧双语分支方式，作为基本参数菜单第 9 项；
  - 采用其中英简称/菜单词条，并按本仓当前定制文案重新适配。

本次译文同步版已完成代码与模拟验证，尚未烧写。此前已烧写的版本仍以 `backup/flash_2026-12-01_bilingual_6m/manifest.json` 为准。

## 用户可见行为

- 默认仍为中文；中文模式下所有原有字符串、菜单逻辑、参数逻辑不变。
- 基本参数菜单由 8 个可达项扩展为 9 个可达项：
  - 第 9 项为“9.语言选择 / 9.LANGUAGE”；
  - 原第 9 项“9.电流平衡/手动均流”入口在原 BIN 中因 UP 钳位 >7 本就不可达，本分支占用该不可达位置。
- 语言页：
  - UP/DOWN 在“中文 / ENGLISH”之间切换；
  - SET 保存并返回基本参数第 9 项；
  - BACK 不保存直接返回；
  - 约 5000 拍无操作超时回主屏。
- 语言保存在 EEPROM 地址 `0xff`（原参数表未使用该地址）；上电由 `ui_language_load()` 读取。
- 恢复出厂/恢复初始参数路径会先把语言写回中文，再执行原厂 EEPROM 复位序列。
- 英文模式下，`disp_string()` 的原显示地址经 `strpool_map()` 命中英文表；未收录地址自动回退中文，保证旧逻辑路径不因漏译而空白。

## 实现结构

| 文件 | 作用 |
|---|---|
| `firmware/inc/firmware_language.h` | 语言常量、EEPROM 地址、语言页伪字符串地址、接口声明 |
| `firmware/src/14_language.c` | `ui_language_load/save/get`，EEPROM 0xff 持久化 |
| `firmware/src/15_language_strings.c` | 162 条地址→英文串；覆盖 158 个唯一 `DISPLAY_*` 地址 + 4 个语言页伪地址 |
| `firmware/src/strpool.c` | 中文字符串池映射后追加 `ui_language_translate()`；语言页中文串内嵌 |
| `firmware/src/02_lcd_display.c` | 补充英文 8×8 字形 `/GJKLQY`、X 专用字形、O 复用数字 0；补充“语言择文”汉字 |
| `firmware/src/07_state_machine.c` | 基本参数第 9 项、语言页按键/超时、状态监视标题英文居中和复位回中文 |
| `tools/generation/generate_string_pool.py` | 同步生成语言伪串映射与翻译钩子，避免手改生成文件漂移 |
| `test/emulation/test_bilingual_ui.py` | 字符串映射、字形宽度、语言页按键与 EEPROM 0xff 执行级契约 |

## 中英对照适配

以交付目录的《英文菜单替换清单.csv》B 方案为译文依据，按页面用途、原显示内容和调用点映射到 141 个 PC6M 显示地址。六相专属词条沿用现有翻译。密码保留六位输入位置，运行时间保留独立的 H/M 列，PID 的 D 参数保留 AUTO 状态，产品型号使用 PC6M-10。

- `9.αmin限制` → `9.AMIN LIM`
- `10主从移相` → `10.PH SFT:`
- `16αmax限制` → `16.AMAX LIM`
- `11αmax限制` → `11.AMAX LIM`
- `6.同步参数校准` / `同步校准` → `6.SYNC CAL` / `SYNC CAL`
- `模选 / 解限` → `MODE / FREE`
- `远程 / 面板 / 瞬动 / 保持` → `REM / PAN / JOG / HOLD`
- 产品信息：`MODEL:PC6M-10 / VER:V2.0 / MFR:XIANPOWER / TEL:02984205750`

完整行保持 16 列；与数值同行的标签限制在列 0..10，避免覆盖列 11 起的数值域。英文 `STOP` 在列 11 的调用使用 5 列宽度，避免越过列 15。

## 字形

原厂紧凑 8×8 字库只有 36 个字符，英文界面新增：

- `/ G J K L Q Y`：新增点阵；
- `X`：沿用本仓 2026-09-01 已授权的 X 扩展点阵；
- `O`：复用原字库数字 `0`；
- 其余大写字母、数字、`% : . + - , *` 均已在原字库中。

16×16 汉字新增“语、言、择、文”；“选”已在既有菜单扩展字形中，不重复添加。

## 验证结果

- 构建：`text 63948 / data 0 / bss 2192`，`firmware.bin` 64508 B；
- SHA-256：`BE41E34B09AC5D6D342E8E73F06C9B45B78A425F7B77710EDC6F30730AB55C50`；
- 英文故障与无故障行均补齐 16 列。运行时间将 `H`、`M` 放在动态数值区之外。双语专项验证故障行整行覆盖和时间单位位置。
- `tools/verification/verify_firmware_equivalence.py`：VECTOR、UART_RX、PIN_CONFIG、GPIO2_INIT、AUTH_CHALLENGE、TIMER1/EINT ISR、TIMER1_MATRIX 126、CRC_MATRIX 5、MODBUS_REGS 65/320、CLOSED_LOOP 6、OUTPUT_STAGE_MATRIX 144、STATE_MACHINE_MATRIX 130、DISPLAY_MATRIX 106、DISPLAY_FULL_EXEC 4、RELAY_DIRECT、XO_FONT 全部 PASS；
- `test/emulation/test_bilingual_ui.py`：162 条英文映射逐条执行、中文抽样映射、语言页 UP/DOWN/SET/BACK、EEPROM 0xff 保存、菜单入口与返回路径全部 PASS；
- 本次英文排版修复复跑双语专项与原 BIN A/B。

## 授权偏离与未验证项

有意偏离原 BIN：

1. 第 9 项由不可达的手动平衡入口改为语言选择；
2. 英文模式替换显示串并新增英文/汉字点阵；
3. 上电多一次 EEPROM 0xff 读取；恢复出厂多一次 0xff 语言写入；
4. 状态监视页采用交付译文 `FAULT ST`，从列 4 居中绘制。

未验证/未关闭：

- 未烧写、未实机；
- 英文 8×8 点阵的实际 LCD 观感（尤其 `/ Q Y`）需实屏确认；
- 未做全状态、全中断交错或真实硬件量化等价证明；
- EEPROM 0xff 的长期保持特性按 AT24C02C 256 字节地址空间设计，但未做真实掉电保持试验。
