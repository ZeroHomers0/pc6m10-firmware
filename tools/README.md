# 工具目录

所有当前维护脚本均从仓库根目录运行，路径通过脚本位置或 `ROOT` 推导，禁止写死本机路径。

## 分类与工具清单

### verification/ — 离线验证（当前主门禁）

| 脚本 | 功能 |
|---|---|
| `verify_firmware_equivalence.py` | **主入口**：加载原始 BIN 与新 ELF，直接执行关键函数做 A/B 差分 |
| `run_software_gates.py` | CI 软件门禁：镜像核对、完整回归、原 BIN A/B、定制/负向/扩展序列 |
| `run_attested_entry.py` | 在验证入口加载镜像时核对金标准与当前镜像/ELF 节内容 |
| `verify_menu_text.py`、`verify_backlight_timeout.py` | 菜单文案与背光超时专项验证 |
| `verify_startup.py`、`verify_startup_adaptation_contract.py` | 启动链与启动适配契约 |
| `check_readwidth.py`、`verify_readwidth_all.py` | 反汇编访问宽度与 `firmware_memory_map.h` 映射宽度一致性 |
| `verify_periph_xref.py`、`verify_mem_xref.py` | 外设/SRAM 地址交叉引用核对 |
| `verify_modbus_c.py`、`verify_sm_addresses.py` | Modbus 写分支、状态机地址专项核对 |
| `verify_strpool.py`、`scan_state_machine_audit.py` | 字符串池与状态机审计辅助 |

### generation/ — 生成源码/报告

| 脚本 | 功能 |
|---|---|
| `generate_string_pool.py` | 生成 `firmware/generated/ui_strings_zh_gbk.c`（GBK 字符串池、簇表、覆写表、`ui_string_resolve()`） |
| `extract_data_segments.py`、`extract_ram_data_image.py` | 提取数据段与原固件 SRAM `.data` 初始镜像 |
| `locate_sram_mirrors.py` | 定位 SRAM 镜像与字符串池地址 |
| `create_control_system_report.py` | 生成控制系统分析报告 |
| `docx_to_markdown_local.py` | 本地 Word 转 Markdown 辅助 |

历史 `generate_globals.py` 为一次性工具，不参与当前语义源码流程。

### audit/ — 独立审计与门禁辅助

| 脚本 | 功能 |
|---|---|
| `branch_gap_negative_controls.py` | 软件门禁负向控制/缺陷注入校验 |
| `audit_crc_tables.py`、`audit_strpool.py`、`audit_function_coverage.py`、`audit_globals.py` | 原固件表、字符串、函数覆盖与历史全局符号审计 |
| 其余 `completion_*`、`menu_*`、`modbus_*`、`lifecycle_*`、`branch_*` 等 | 历史/专项审计取证脚本，按对应分析报告使用 |

### docs/ — 文档生成

| 脚本 | 功能 |
|---|---|
| `generate_pc6m_software_design_doc.py` | 生成软件设计及开发文档（含结构/禁用表述/标题检查） |

### flash/ — 烧写辅助

| 脚本/目录 | 功能 |
|---|---|
| `flash_release.sh`、`flash_release.ps1`、`flash_release.bat` | 发布固件打包与烧写辅助（烧写前须遵守 `操作文档.md` 安全前置） |
| `package_flash_tool.py` | 打包固件/J-Link 烧写工具 zip |

### ghidra/ — Ghidra 分析辅助

Ghidra 脚本与 Java 插件，仅用于原始逆向证据复核，不参与固件编译。

### w8/ — 实机阶段辅助（历史/可选）

串口、Modbus、波形、备份与栈水位分析脚本；W8 分级实测流程已废弃，当前仅作实机排障辅助。

### jlink/ — 免安装 J-Link 最小集

`JLink.exe` + DLL + USB 驱动，是项目唯一 J-Link 调用路径；命令见 `操作文档.md`。

### legacy/ — 一次性历史工具（仅供追溯）

| 子目录 | 内容 |
|---|---|
| `legacy/archive/` | 早期反编译/解压/分支表提取脚本 |
| `legacy/maintenance/` | 历史批量重命名、局部改名、常量替换和读宽修复脚本 |

历史工具不参与当前构建和测试流程；原始证据保留在 `evidence/`。
